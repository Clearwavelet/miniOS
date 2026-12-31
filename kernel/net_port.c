/* net_port.c - polled lwIP port for miniOS.
 *
 * There is no tcpip thread and no lwIP socket/netconn API.  The kernel drives
 * the device and lwIP's timeout list from the same single-threaded scheduler.
 */
#include "miniOS.h"
#include "mini_net.h"

#include <lwip/opt.h>
#include <lwip/init.h>
#include <lwip/netif.h>
#include <lwip/ip4_addr.h>
#include <lwip/etharp.h>
#include <lwip/dns.h>
#include <lwip/ip_addr.h>
#include <lwip/timeouts.h>
#include <lwip/sys.h>
#include <netif/ethernet.h>
#include <string.h>

#define MTIME_ADDR       0x0200bff8UL
#define MTIME_FREQ       10000000UL
#define MS_TICKS         (MTIME_FREQ / 1000UL)

static struct netif mini_netif;
static int mini_net_ready;
static unsigned long net_boot_mtime;
static int net_clock_started;

static unsigned long net_mtime(void)
{
    return *(volatile unsigned long *)MTIME_ADDR;
}

/* lwIP's NO_SYS timer API uses milliseconds.  QEMU virt's CLINT runs at 10 MHz. */
u32_t sys_now(void)
{
    unsigned long now = net_mtime();
    if (!net_clock_started) {
        net_boot_mtime = now;
        net_clock_started = 1;
    }
    return (u32_t)((now - net_boot_mtime) / MS_TICKS);
}

u32_t sys_jiffies(void)
{
    return sys_now();
}

/* A small, deterministic PRNG is sufficient for lwIP's initial sequence
 * numbers; it does not claim to provide cryptographic randomness. */
unsigned int mini_os_lwip_rand(void)
{
    static unsigned int state;
    if (!state)
        state = (unsigned int)(net_mtime() ^ 0x9e3779b9U);
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

static err_t mini_net_linkoutput(struct netif *netif, struct pbuf *p)
{
    (void)netif;
    return virtio_net_linkoutput(netif, p) == 0 ? ERR_OK : ERR_IF;
}

static err_t mini_netif_init(struct netif *netif)
{
    uint8_t mac[6];
    virtio_net_get_mac(mac);

    netif->name[0] = 'e';
    netif->name[1] = 'n';
    netif->mtu = 1500;
    netif->hwaddr_len = 6;
    for (int i = 0; i < 6; i++)
        netif->hwaddr[i] = mac[i];
    netif->flags = NETIF_FLAG_BROADCAST | NETIF_FLAG_ETHARP |
                   NETIF_FLAG_ETHERNET;
    netif->output = etharp_output;
    netif->linkoutput = mini_net_linkoutput;
    return ERR_OK;
}

int mini_net_init(void)
{
    ip4_addr_t ip, mask, gw;
    ip_addr_t dns;

    if (mini_net_ready)
        return 0;
    if (!virtio_net_present())
        return -1;

    lwip_init();
    IP4_ADDR(&ip, 10, 0, 2, 15);
    IP4_ADDR(&mask, 255, 255, 255, 0);
    IP4_ADDR(&gw, 10, 0, 2, 2);
    if (!netif_add(&mini_netif, &ip, &mask, &gw, NULL,
                   mini_netif_init, ethernet_input))
        return -1;
    netif_set_default(&mini_netif);
    netif_set_link_up(&mini_netif);
    netif_set_up(&mini_netif);

    IP4_ADDR(&dns, 10, 0, 2, 3);
    dns_setserver(0, &dns);
    mini_net_ready = 1;
#if MINIOS_TRACE
    puts("[net] lwIP ready: 10.0.2.15/24 gw=10.0.2.2 dns=10.0.2.3\n");
#endif
    return 0;
}

int mini_net_present(void)
{
    return mini_net_ready && virtio_net_present();
}

struct netif *mini_net_default(void)
{
    return mini_net_ready ? &mini_netif : NULL;
}

void mini_net_poll(void)
{
    if (!mini_net_ready)
        return;
    virtio_net_poll(&mini_netif);
    sys_check_timeouts();
}

static int resolve_done;
static int resolve_failed;
static ip_addr_t resolve_result;

static void mini_dns_found(const char *name, const ip_addr_t *addr, void *arg)
{
    (void)name; (void)arg;
    resolve_done = 1;
    resolve_failed = !addr;
    if (addr) resolve_result = *addr;
}

int mini_net_resolve(const char *name, uint32_t *addr)
{
    ip_addr_t result;
    err_t err;
    u32_t started;

    if (!mini_net_ready || !name || !addr)
        return -1;
    resolve_done = 0;
    resolve_failed = 0;
    err = dns_gethostbyname(name, &result, mini_dns_found, NULL);
    if (err == ERR_OK) {
        *addr = ip4_addr_get_u32(&result);
        return 0;
    }
    if (err != ERR_INPROGRESS)
        return -1;

    started = sys_now();
    for (;;) {
        mini_net_poll();
        if (resolve_done) {
            if (resolve_failed)
                return -1;
            *addr = ip4_addr_get_u32(&resolve_result);
            return 0;
        }
        /* DNS has its own retry timers.  Bound the synchronous resolver so
         * a missing DNS server cannot trap the kernel in an infinite loop. */
        if ((u32_t)(sys_now() - started) > 5000)
            return -1;
    }
}

static void net_config_ip(uint8_t *out, const ip4_addr_t *addr)
{
    if (!out) return;
    for (int i = 0; i < 4; i++)
        out[i] = ip4_addr_get_byte(addr, i);
}

void mini_net_get_config(uint8_t *ip, uint8_t *mask, uint8_t *gw,
                         uint8_t *dns, uint8_t *mac)
{
    if (ip) for (int i = 0; i < 4; i++) ip[i] = 0;
    if (mask) for (int i = 0; i < 4; i++) mask[i] = 0;
    if (gw) for (int i = 0; i < 4; i++) gw[i] = 0;
    if (dns) for (int i = 0; i < 4; i++) dns[i] = 0;
    if (mac) for (int i = 0; i < 6; i++) mac[i] = 0;
    if (!mini_net_ready)
        return;

    net_config_ip(ip, &mini_netif.ip_addr);
    net_config_ip(mask, &mini_netif.netmask);
    net_config_ip(gw, &mini_netif.gw);
    if (dns) {
        const ip_addr_t *server = dns_getserver(0);
        if (server) net_config_ip(dns, server);
    }
    if (mac) virtio_net_get_mac(mac);
}
