/* socket.c - a small IPv4 socket/fd backend for the polled lwIP stack.
 *
 * There is deliberately no lwIP socket or netconn API here.  Each socket
 * owns an raw/TCP/UDP PCB and a kernel-owned receive queue.  lwIP callbacks
 * only copy packet data into that queue; user buffers are touched solely by
 * the syscall which is currently running in the owning process.
 */
#include "miniOS.h"
#include "mini_net.h"
#include "mini_sock.h"

#include <errno.h>
#include <string.h>
#include <net/if.h>
#include <linux/sockios.h>

#include <lwip/opt.h>
#include <lwip/err.h>
#include <lwip/pbuf.h>
#include <lwip/tcp.h>
#include <lwip/udp.h>
#include <lwip/raw.h>
#include <lwip/ip4_addr.h>
#include <lwip/def.h>
#include <lwip/netif.h>

#define SOCK_AF_INET 2
#define SOCK_PROTO_TCP 6
#define SOCK_PROTO_UDP 17
#define SOCK_PROTO_ICMP 1

#define SOCK_UNCONNECTED 0
#define SOCK_CONNECTING  1
#define SOCK_CONNECTED   2
#define SOCK_FAILED      3

struct sock_packet {
    uint16_t len;
    uint16_t off;
    uint16_t port;                /* network byte order */
    uint32_t addr;                /* network byte order */
    uint8_t data[MINI_SOCK_RX_SLOT_SIZE];
};

struct mini_socket {
    int used;
    int refs;
    int type;
    int protocol;
    int connect_state;
    int connect_error;
    int rx_error;
    int rx_eof;
    int tx_wait;
    int reuseaddr;
    int socket_error;

    union {
        struct tcp_pcb *tcp;
        struct udp_pcb *udp;
        struct raw_pcb *raw;
        void *any;
    } pcb;

    int rx_head;
    int rx_count;
    struct sock_packet packets[MINI_SOCK_RX_SLOTS];
};

static struct mini_socket sockets[MINI_SOCK_MAX];

/* tcp_process_refused_data() is intentionally part of lwIP's private API,
 * but it is the only way to retry a TCP pbuf after our fixed queue drains. */
extern err_t tcp_process_refused_data(struct tcp_pcb *pcb);

static struct mini_socket *sock_get(int idx)
{
    if (idx < 0 || idx >= MINI_SOCK_MAX || !sockets[idx].used)
        return NULL;
    return &sockets[idx];
}

static int map_lwip_error(err_t err)
{
    switch (err) {
    case ERR_OK:         return 0;
    case ERR_MEM:        return -ENOMEM;
    case ERR_BUF:        return -ENOBUFS;
    case ERR_TIMEOUT:    return -ETIMEDOUT;
    case ERR_RTE:        return -ENETUNREACH;
    case ERR_INPROGRESS: return -EINPROGRESS;
    case ERR_VAL:
    case ERR_ARG:        return -EINVAL;
    case ERR_WOULDBLOCK: return -EAGAIN;
    case ERR_USE:        return -EADDRINUSE;
    case ERR_ALREADY:    return -EALREADY;
    case ERR_ISCONN:     return -EISCONN;
    case ERR_CONN:       return -ENOTCONN;
    case ERR_IF:         return -EIO;
    case ERR_ABRT:       return -ECONNABORTED;
    case ERR_RST:        return -ECONNRESET;
    case ERR_CLSD:       return -ENOTCONN;
    default:             return -EIO;
    }
}

static int addr_from_user(ip_addr_t *out, const struct mini_sockaddr_in *in)
{
    if (!out || !in || in->family != SOCK_AF_INET)
        return -EAFNOSUPPORT;
    ip4_addr_set_u32(out, in->addr);
    return 0;
}

static void addr_to_user(struct mini_sockaddr_in *out, const ip_addr_t *in,
                         uint16_t host_port)
{
    memset(out, 0, sizeof(*out));
    out->family = SOCK_AF_INET;
    out->port = lwip_htons(host_port);
    out->addr = ip4_addr_get_u32(in);
}

static int queue_push(struct mini_socket *s, const struct pbuf *p,
                      const ip_addr_t *addr, uint16_t port)
{
    int tail;
    struct sock_packet *qp;

    if (!p || p->tot_len == 0 || p->tot_len > MINI_SOCK_RX_SLOT_SIZE)
        return -1;
    if (s->rx_count >= MINI_SOCK_RX_SLOTS)
        return -1;
    tail = (s->rx_head + s->rx_count) % MINI_SOCK_RX_SLOTS;
    qp = &s->packets[tail];
    if (pbuf_copy_partial(p, qp->data, p->tot_len, 0) != p->tot_len)
        return -1;
    qp->len = p->tot_len;
    qp->off = 0;
    qp->port = lwip_htons(port);
    qp->addr = addr ? ip4_addr_get_u32(addr) : 0;
    s->rx_count++;
    return 0;
}

static void queue_pop(struct mini_socket *s)
{
    if (s->rx_count <= 0)
        return;
    s->rx_head = (s->rx_head + 1) % MINI_SOCK_RX_SLOTS;
    s->rx_count--;
    if (s->rx_count == 0)
        s->rx_head = 0;
}

/* The callback prototype returns err_t; keep the pbuf length before freeing. */
static err_t tcp_recv_callback(void *arg, struct tcp_pcb *pcb,
                               struct pbuf *p, err_t err)
{
    struct mini_socket *s = arg;
    u16_t len;
    (void)err;
    if (!s || !s->used || s->pcb.tcp != pcb) {
        if (p) pbuf_free(p);
        return ERR_OK;
    }
    if (!p) {
        s->rx_eof = 1;
        return ERR_OK;
    }
    len = p->tot_len;
    if (queue_push(s, p, &pcb->remote_ip, pcb->remote_port) != 0)
        return ERR_WOULDBLOCK;
    pbuf_free(p);
    tcp_recved(pcb, len);
    return ERR_OK;
}

static err_t tcp_connected_cb(void *arg, struct tcp_pcb *pcb, err_t err)
{
    struct mini_socket *s = arg;
    (void)pcb;
    if (!s || !s->used)
        return ERR_OK;
    if (err == ERR_OK) {
        s->connect_state = SOCK_CONNECTED;
        s->connect_error = 0;
        s->tx_wait = 0;
    } else {
        s->connect_state = SOCK_FAILED;
        s->connect_error = map_lwip_error(err);
    }
    return ERR_OK;
}

static err_t tcp_sent_cb(void *arg, struct tcp_pcb *pcb, u16_t len)
{
    struct mini_socket *s = arg;
    (void)pcb; (void)len;
    if (s && s->used)
        s->tx_wait = 0;
    return ERR_OK;
}

static void tcp_err_cb(void *arg, err_t err)
{
    struct mini_socket *s = arg;
    if (!s || !s->used)
        return;
    /* lwIP has already freed the PCB when this callback runs. */
    s->pcb.tcp = NULL;
    s->connect_state = SOCK_FAILED;
    s->connect_error = map_lwip_error(err);
    s->rx_error = s->connect_error ? s->connect_error : -ECONNRESET;
    s->tx_wait = 0;
}

static void udp_recv_cb(void *arg, struct udp_pcb *pcb, struct pbuf *p,
                        const ip_addr_t *addr, u16_t port)
{
    struct mini_socket *s = arg;
    (void)pcb;
    if (!s || !s->used) {
        if (p) pbuf_free(p);
        return;
    }
    if (p && queue_push(s, p, addr, port) == 0) {
        pbuf_free(p);
    } else if (p) {
        /* Datagrams cannot be retried like a TCP byte stream. */
        pbuf_free(p);
    }
}

static u8_t raw_recv_cb(void *arg, struct raw_pcb *pcb, struct pbuf *p,
                        const ip_addr_t *addr)
{
    struct mini_socket *s = arg;
    (void)pcb;
    if (!s || !s->used)
        return 0;
    /* The raw callback sees the complete IPv4 packet, before lwIP removes
     * the IP header.  Do not eat it: returning zero lets ICMP also process
     * the packet and, more importantly, keeps lwIP's pbuf ownership intact. */
    if (p && queue_push(s, p, addr, 0) == 0)
        return 0;
    return 0;
}

static void destroy_socket(struct mini_socket *s)
{
    if (s->type == MINI_SOCK_STREAM && s->pcb.tcp) {
        struct tcp_pcb *pcb = s->pcb.tcp;
        tcp_arg(pcb, NULL);
        tcp_recv(pcb, NULL);
        tcp_sent(pcb, NULL);
        tcp_err(pcb, NULL);
        if (tcp_close(pcb) != ERR_OK)
            tcp_abort(pcb);
    } else if (s->type == MINI_SOCK_DGRAM && s->pcb.udp) {
        struct udp_pcb *pcb = s->pcb.udp;
        udp_recv(pcb, NULL, NULL);
        udp_remove(pcb);
    } else if (s->type == MINI_SOCK_RAW && s->pcb.raw) {
        struct raw_pcb *pcb = s->pcb.raw;
        raw_recv(pcb, NULL, NULL);
        raw_remove(pcb);
    }
    s->pcb.any = NULL;
    s->used = 0;
    s->refs = 0;
    s->rx_head = 0;
    s->rx_count = 0;
}

void mini_sock_init(void)
{
    memset(sockets, 0, sizeof(sockets));
}

int mini_sock_create(int domain, int type, int protocol)
{
    int idx;
    struct mini_socket *s;

    if (domain != SOCK_AF_INET)
        return -EAFNOSUPPORT;
    if (type != MINI_SOCK_STREAM && type != MINI_SOCK_DGRAM &&
        type != MINI_SOCK_RAW)
        return -EOPNOTSUPP;
    if (!mini_net_present())
        return -ENODEV;
    if ((type == MINI_SOCK_STREAM && protocol != 0 && protocol != SOCK_PROTO_TCP) ||
        (type == MINI_SOCK_DGRAM && protocol != 0 && protocol != SOCK_PROTO_UDP) ||
        (type == MINI_SOCK_RAW && protocol == SOCK_PROTO_TCP))
        return -EPROTONOSUPPORT;

    for (idx = 0; idx < MINI_SOCK_MAX; idx++)
        if (!sockets[idx].used)
            break;
    if (idx == MINI_SOCK_MAX)
        return -ENFILE;
    s = &sockets[idx];
    memset(s, 0, sizeof(*s));
    s->used = 1;
    s->refs = 1;
    s->type = type;
    s->protocol = protocol;
    s->connect_state = SOCK_UNCONNECTED;

    if (type == MINI_SOCK_STREAM) {
        s->pcb.tcp = tcp_new();
        if (!s->pcb.tcp) {
            s->used = 0;
            return -ENOMEM;
        }
        tcp_arg(s->pcb.tcp, s);
        tcp_recv(s->pcb.tcp, tcp_recv_callback);
        tcp_sent(s->pcb.tcp, tcp_sent_cb);
        tcp_err(s->pcb.tcp, tcp_err_cb);
        tcp_nagle_disable(s->pcb.tcp);
    } else if (type == MINI_SOCK_DGRAM) {
        s->pcb.udp = udp_new();
        if (!s->pcb.udp) {
            s->used = 0;
            return -ENOMEM;
        }
        udp_recv(s->pcb.udp, udp_recv_cb, s);
    } else {
        s->pcb.raw = raw_new((u8_t)protocol);
        if (!s->pcb.raw) {
            s->used = 0;
            return -ENOMEM;
        }
        raw_recv(s->pcb.raw, raw_recv_cb, s);
    }
    return idx;
}

void mini_sock_addref(int idx)
{
    struct mini_socket *s = sock_get(idx);
    if (s && s->refs > 0)
        s->refs++;
}

void mini_sock_release(int idx)
{
    struct mini_socket *s = sock_get(idx);
    if (!s || s->refs <= 0)
        return;
    if (--s->refs == 0)
        destroy_socket(s);
}

int mini_sock_bind(int idx, const struct mini_sockaddr_in *addr)
{
    struct mini_socket *s = sock_get(idx);
    ip_addr_t ip;
    uint16_t port;
    err_t err;
    int rc;

    if (!s) return -EBADF;
    if (!addr || addr->family != SOCK_AF_INET) return -EAFNOSUPPORT;
    rc = addr_from_user(&ip, addr);
    if (rc) return rc;
    port = lwip_ntohs(addr->port);
    if (s->type == MINI_SOCK_STREAM)
        err = tcp_bind(s->pcb.tcp, &ip, port);
    else if (s->type == MINI_SOCK_DGRAM)
        err = udp_bind(s->pcb.udp, &ip, port);
    else
        err = raw_bind(s->pcb.raw, &ip);
    return map_lwip_error(err);
}

int mini_sock_connect(int idx, const struct mini_sockaddr_in *addr)
{
    struct mini_socket *s = sock_get(idx);
    ip_addr_t ip;
    uint16_t port;
    err_t err;
    int rc;

    if (!s) return -EBADF;
    if (s->connect_state == SOCK_FAILED)
        return s->connect_error;
    if (s->connect_state == SOCK_CONNECTED)
        return 0;
    if (s->connect_state == SOCK_CONNECTING)
        return -EINPROGRESS;
    if (!addr || addr->family != SOCK_AF_INET) return -EAFNOSUPPORT;
    rc = addr_from_user(&ip, addr);
    if (rc) return rc;
    port = lwip_ntohs(addr->port);

    if (s->type == MINI_SOCK_STREAM) {
        err = tcp_connect(s->pcb.tcp, &ip, port, tcp_connected_cb);
        if (err == ERR_OK) {
            s->connect_state = SOCK_CONNECTING;
            return -EINPROGRESS;
        }
        s->connect_state = SOCK_FAILED;
        s->connect_error = map_lwip_error(err);
        return s->connect_error;
    }
    if (s->type == MINI_SOCK_DGRAM)
        err = udp_connect(s->pcb.udp, &ip, port);
    else
        err = raw_connect(s->pcb.raw, &ip);
    if (err == ERR_OK) {
        s->connect_state = SOCK_CONNECTED;
        return 0;
    }
    s->connect_state = SOCK_FAILED;
    s->connect_error = map_lwip_error(err);
    return s->connect_error;
}

static long send_datagram(struct mini_socket *s, const void *buf, long len,
                          const struct mini_sockaddr_in *dst)
{
    struct pbuf *p;
    ip_addr_t ip;
    uint16_t port;
    err_t err;
    pbuf_layer layer = s->type == MINI_SOCK_RAW ? PBUF_IP : PBUF_TRANSPORT;

    if (len < 0 || len > 65535)
        return -EMSGSIZE;
    if (dst) {
        int rc = addr_from_user(&ip, dst);
        if (rc) return rc;
        port = lwip_ntohs(dst->port);
    } else {
        if (s->type == MINI_SOCK_RAW) {
            if (!(s->pcb.raw->flags & RAW_FLAGS_CONNECTED))
                return -EDESTADDRREQ;
            ip = s->pcb.raw->remote_ip;
            port = 0;
        } else {
            if (!(s->pcb.udp->flags & UDP_FLAGS_CONNECTED))
                return -EDESTADDRREQ;
            ip = s->pcb.udp->remote_ip;
            port = s->pcb.udp->remote_port;
        }
    }
    p = pbuf_alloc(layer, (u16_t)len, PBUF_RAM);
    if (!p)
        return -ENOMEM;
    if (len && pbuf_take(p, buf, (u16_t)len) != ERR_OK) {
        pbuf_free(p);
        return -EIO;
    }
    if (s->type == MINI_SOCK_RAW)
        err = dst ? raw_sendto(s->pcb.raw, p, &ip) : raw_send(s->pcb.raw, p);
    else
        err = dst ? udp_sendto(s->pcb.udp, p, &ip, port) : udp_send(s->pcb.udp, p);
    pbuf_free(p);
    if (err != ERR_OK)
        return map_lwip_error(err);
    return len;
}

long mini_sock_send(int idx, const void *buf, long len, int flags,
                    const struct mini_sockaddr_in *dst)
{
    struct mini_socket *s = sock_get(idx);
    long sent = 0;
    (void)flags;

    if (!s) return -EBADF;
    if (len < 0) return -EINVAL;
    if (len == 0) return 0;
    if (!buf) return -EFAULT;
    if (s->type != MINI_SOCK_STREAM)
        return send_datagram(s, buf, len, dst);

    if (s->connect_state == SOCK_FAILED)
        return s->connect_error;
    if (s->connect_state != SOCK_CONNECTED || !s->pcb.tcp)
        return s->connect_state == SOCK_UNCONNECTED ? -ENOTCONN : -EAGAIN;

    while (sent < len) {
        u16_t chunk = (u16_t)(len - sent > 65535 ? 65535 : len - sent);
        err_t err;
        if (chunk > tcp_sndbuf(s->pcb.tcp))
            chunk = tcp_sndbuf(s->pcb.tcp);
        if (chunk == 0) {
            s->tx_wait = 1;
            break;
        }
        err = tcp_write(s->pcb.tcp, (const char *)buf + sent, chunk,
                        TCP_WRITE_FLAG_COPY);
        if (err != ERR_OK) {
            if (err == ERR_MEM) {
                s->tx_wait = 1;
                break;
            }
            if (sent) break;
            return map_lwip_error(err);
        }
        sent += chunk;
    }
    if (sent)
        tcp_output(s->pcb.tcp);
    if (sent == 0 && s->tx_wait)
        return -EAGAIN;
    return sent;
}

long mini_sock_recv(int idx, void *buf, long len, int flags,
                    struct mini_sockaddr_in *src)
{
    struct mini_socket *s = sock_get(idx);
    struct sock_packet *qp;
    long take;

    if (!s) return -EBADF;
    if (len < 0) return -EINVAL;
    if (len == 0) return 0;
    if (!buf) return -EFAULT;
    if (s->rx_count == 0) {
        if (s->rx_error) return s->rx_error;
        if (s->rx_eof) return 0;
        if (s->type == MINI_SOCK_STREAM) {
            if (s->connect_state == SOCK_FAILED) return s->connect_error;
            if (s->connect_state == SOCK_UNCONNECTED) return -ENOTCONN;
        }
        return -EAGAIN;
    }

    qp = &s->packets[s->rx_head];
    take = qp->len - qp->off;
    if (take > len) take = len;
    if (src) {
        struct mini_sockaddr_in tmp;
        memset(&tmp, 0, sizeof(tmp));
        tmp.family = SOCK_AF_INET;
        tmp.port = qp->port;
        tmp.addr = qp->addr;
        *src = tmp;
    }
    memcpy(buf, qp->data + qp->off, (size_t)take);
    if (!(flags & MINI_MSG_PEEK)) {
        if (s->type == MINI_SOCK_STREAM) {
            qp->off = (uint16_t)(qp->off + take);
            if (qp->off == qp->len) {
                queue_pop(s);
                if (s->type == MINI_SOCK_STREAM && s->pcb.tcp &&
                    s->pcb.tcp->refused_data && !s->rx_error)
                    tcp_process_refused_data(s->pcb.tcp);
            }
        } else {
            /* A datagram is one recv operation; excess bytes are discarded. */
            queue_pop(s);
        }
    }
    return take;
}

int mini_sock_ready(int idx, int events)
{
    struct mini_socket *s = sock_get(idx);
    int ready = 0;
    if (!s) return MINI_SOCK_EVENT_ERROR;
    if (events & MINI_SOCK_EVENT_READ) {
        if (s->rx_count || s->rx_eof || s->rx_error) ready |= MINI_SOCK_EVENT_READ;
    }
    if (events & MINI_SOCK_EVENT_WRITE) {
        if (s->type != MINI_SOCK_STREAM ||
            (s->connect_state == SOCK_CONNECTED && !s->tx_wait))
            ready |= MINI_SOCK_EVENT_WRITE;
    }
    if (s->rx_error || s->connect_error) ready |= MINI_SOCK_EVENT_ERROR;
    if (s->rx_eof) ready |= MINI_SOCK_EVENT_HUP;
    return ready;
}

int mini_sock_wait_ready(int idx, int operation)
{
    struct mini_socket *s = sock_get(idx);
    if (!s) return 1;
    if (operation == MINI_SOCK_WAIT_CONNECT)
        return s->connect_state != SOCK_CONNECTING &&
               s->connect_state != SOCK_UNCONNECTED;
    if (operation == MINI_SOCK_WAIT_READ)
        return s->rx_count > 0 || s->rx_eof || s->rx_error ||
               s->connect_state == SOCK_FAILED;
    if (operation == MINI_SOCK_WAIT_WRITE)
        return s->rx_error || s->connect_error ||
               (s->type != MINI_SOCK_STREAM) ||
               (s->connect_state == SOCK_CONNECTED && !s->tx_wait) ||
               s->connect_state == SOCK_FAILED;
    return 1;
}

static int interface_matches(const char *name)
{
    struct netif *netif = mini_net_default();
    (void)netif;
    return name && ((name[0] == 'e' && name[1] == 'n' && name[2] == '0' && name[3] == 0) ||
                    (name[0] == 'e' && name[1] == 't' && name[2] == 'h' && name[3] == '0' && name[4] == 0));
}

static void fill_ifaddr(struct sockaddr *sa, const ip_addr_t *addr)
{
    struct sockaddr_in *sin = (struct sockaddr_in *)sa;
    memset(sin, 0, sizeof(*sin));
    sin->sin_family = SOCK_AF_INET;
    sin->sin_addr.s_addr = ip4_addr_get_u32(addr);
}

int mini_sock_ioctl(int idx, unsigned long request, void *arg)
{
    struct mini_socket *s = sock_get(idx);
    struct netif *netif;
    struct ifreq *ifr = arg;
    (void)s;

    if (!s) return -EBADF;
    netif = mini_net_default();
    if (!netif) return -ENODEV;

    if (request == SIOCGIFCONF) {
        struct ifconf *ifc = arg;
        if (!ifc || !ifc->ifc_req) return -EFAULT;
        if (ifc->ifc_len < (int)sizeof(struct ifreq)) return -ENOSPC;
        memset(ifc->ifc_req, 0, sizeof(struct ifreq));
        strcpy(ifc->ifc_req->ifr_name, "en0");
        fill_ifaddr(&ifc->ifc_req->ifr_addr, &netif->ip_addr);
        ifc->ifc_len = sizeof(struct ifreq);
        return 0;
    }
    if (!ifr || !interface_matches(ifr->ifr_name)) return -ENODEV;

    switch (request) {
    case SIOCGIFFLAGS:
        ifr->ifr_flags = (short)((netif->flags & NETIF_FLAG_UP ? IFF_UP : 0) |
                                 (netif->flags & NETIF_FLAG_LINK_UP ? IFF_RUNNING : 0) |
                                 IFF_BROADCAST | IFF_MULTICAST);
        return 0;
    case SIOCSIFFLAGS:
        if (ifr->ifr_flags & IFF_UP) netif_set_up(netif);
        else netif_set_down(netif);
        return 0;
    case SIOCGIFADDR:
        fill_ifaddr(&ifr->ifr_addr, &netif->ip_addr);
        return 0;
    case SIOCSIFADDR: {
        struct sockaddr_in *sin = (struct sockaddr_in *)&ifr->ifr_addr;
        if (sin->sin_family != SOCK_AF_INET) return -EAFNOSUPPORT;
        ip4_addr_set_u32(&netif->ip_addr, sin->sin_addr.s_addr);
        return 0;
    }
    case SIOCGIFNETMASK:
        fill_ifaddr(&ifr->ifr_netmask, &netif->netmask);
        return 0;
    case SIOCSIFNETMASK: {
        struct sockaddr_in *sin = (struct sockaddr_in *)&ifr->ifr_netmask;
        if (sin->sin_family != SOCK_AF_INET) return -EAFNOSUPPORT;
        ip4_addr_set_u32(&netif->netmask, sin->sin_addr.s_addr);
        return 0;
    }
    case SIOCGIFBRDADDR: {
        ip_addr_t broadcast;
        ip4_addr_set_u32(&broadcast, netif->ip_addr.addr | ~netif->netmask.addr);
        fill_ifaddr(&ifr->ifr_broadaddr, &broadcast);
        return 0;
    }
    case SIOCGIFHWADDR:
        memset(&ifr->ifr_hwaddr, 0, sizeof(ifr->ifr_hwaddr));
        ifr->ifr_hwaddr.sa_family = 1; /* ARPHRD_ETHER */
        memcpy(ifr->ifr_hwaddr.sa_data, netif->hwaddr, 6);
        return 0;
    case SIOCGIFMTU:
        ifr->ifr_mtu = netif->mtu;
        return 0;
    case SIOCSIFMTU:
        if (ifr->ifr_mtu < 68 || ifr->ifr_mtu > 1500) return -EINVAL;
        netif->mtu = ifr->ifr_mtu;
        return 0;
    case SIOCGIFMETRIC:
        ifr->ifr_metric = 0;
        return 0;
    case SIOCGIFTXQLEN:
        ifr->ifr_mtu = 1; /* ifr_qlen aliases ifru_mtu in BusyBox */
        return 0;
    case SIOCGIFMAP:
        memset(&ifr->ifr_map, 0, sizeof(ifr->ifr_map));
        return 0;
    default:
        return -EOPNOTSUPP;
    }
}

int mini_sock_getsockname(int idx, struct mini_sockaddr_in *addr)
{
    struct mini_socket *s = sock_get(idx);
    if (!s || !addr) return -EBADF;
    if (s->type == MINI_SOCK_STREAM && s->pcb.tcp)
        addr_to_user(addr, &s->pcb.tcp->local_ip, s->pcb.tcp->local_port);
    else if (s->type == MINI_SOCK_DGRAM && s->pcb.udp)
        addr_to_user(addr, &s->pcb.udp->local_ip, s->pcb.udp->local_port);
    else if (s->type == MINI_SOCK_RAW && s->pcb.raw)
        addr_to_user(addr, &s->pcb.raw->local_ip, 0);
    else
        return -ENOTCONN;
    return 0;
}

int mini_sock_getpeername(int idx, struct mini_sockaddr_in *addr)
{
    struct mini_socket *s = sock_get(idx);
    if (!s || !addr) return -EBADF;
    if (s->connect_state != SOCK_CONNECTED) return -ENOTCONN;
    if (s->type == MINI_SOCK_STREAM && s->pcb.tcp)
        addr_to_user(addr, &s->pcb.tcp->remote_ip, s->pcb.tcp->remote_port);
    else if (s->type == MINI_SOCK_DGRAM && s->pcb.udp)
        addr_to_user(addr, &s->pcb.udp->remote_ip, s->pcb.udp->remote_port);
    else if (s->type == MINI_SOCK_RAW && s->pcb.raw)
        addr_to_user(addr, &s->pcb.raw->remote_ip, 0);
    else
        return -ENOTCONN;
    return 0;
}

int mini_sock_setsockopt(int idx, int level, int option,
                         const void *value, unsigned len)
{
    struct mini_socket *s = sock_get(idx);
    (void)value; (void)len;
    if (!s) return -EBADF;
    if (level != 1) return -ENOPROTOOPT;
    if (option == 2) {             /* SO_REUSEADDR */
        s->reuseaddr = value && *(const int *)value;
        return 0;
    }
    if (option == 6 || option == 9) /* broadcast / keepalive: accepted no-ops */
        return 0;
    return -ENOPROTOOPT;
}

int mini_sock_getsockopt(int idx, int level, int option,
                         void *value, unsigned *len)
{
    struct mini_socket *s = sock_get(idx);
    if (!s || !value || !len) return -EBADF;
    if (level != 1) return -ENOPROTOOPT;
    if (option == 0x1008) {        /* SO_TYPE */
        if (*len < (unsigned)sizeof(int)) return -EINVAL;
        *(int *)value = s->type;
        *len = sizeof(int);
        return 0;
    }
    if (option == 0x1007) {        /* SO_ERROR */
        int error = s->socket_error ? s->socket_error : s->rx_error;
        if (*len < (unsigned)sizeof(int)) return -EINVAL;
        *(int *)value = error ? -error : 0;
        s->socket_error = 0;
        *len = sizeof(int);
        return 0;
    }
    if (option == 2) {             /* SO_REUSEADDR */
        if (*len < (unsigned)sizeof(int)) return -EINVAL;
        *(int *)value = s->reuseaddr;
        *len = sizeof(int);
        return 0;
    }
    return -ENOPROTOOPT;
}

int mini_sock_shutdown(int idx, int how)
{
    struct mini_socket *s = sock_get(idx);
    err_t err;
    if (!s) return -EBADF;
    if (s->type != MINI_SOCK_STREAM) return -ENOTCONN;
    if (!s->pcb.tcp || s->connect_state != SOCK_CONNECTED) return -ENOTCONN;
    err = tcp_shutdown(s->pcb.tcp, how == 0 || how == 2,
                       how == 1 || how == 2);
    return map_lwip_error(err);
}
