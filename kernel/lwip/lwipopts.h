#ifndef MINIOS_LWIPOPTS_H
#define MINIOS_LWIPOPTS_H

/* miniOS uses lwIP as a polled, callback-only IPv4 stack.  There is no
 * tcpip thread, socket API, netconn API, DHCP, IPv6, or IP fragmentation. */
#define NO_SYS                         1
#define LWIP_TIMERS                    1
#define LWIP_TIMERS_CUSTOM             0
#define LWIP_TCPIP_CORE_LOCKING        0
#define LWIP_TCPIP_CORE_LOCKING_INPUT  0
#define SYS_LIGHTWEIGHT_PROT           0

#define LWIP_IPV4                      1
#define LWIP_IPV6                      0
#define LWIP_SINGLE_NETIF              1
#define LWIP_NETIF_LOOPBACK            0
#define LWIP_HAVE_LOOPIF               0
#define LWIP_ARP                       1
#define LWIP_ETHERNET                  1
#define LWIP_RAW                       1
#define LWIP_UDP                       1
#define LWIP_TCP                       1
#define LWIP_ICMP                      1
#define LWIP_DNS                       1
#define LWIP_DHCP                      0
#define LWIP_AUTOIP                    0
#define LWIP_ACD                       0
#define LWIP_IGMP                      0
#define IP_REASSEMBLY                  0
#define IP_FRAG                        0
#define IP_OPTIONS_ALLOWED             0
#define IP_FORWARD                     0

#define LWIP_SOCKET                    0
#define LWIP_NETCONN                   0
#define LWIP_COMPAT_SOCKETS            0
#define LWIP_SOCKET_SELECT             0
#define LWIP_SOCKET_POLL               0
#define LWIP_NETIF_API                 0
#define LWIP_EVENT_API                 0
#define LWIP_CALLBACK_API              1
#define LWIP_ALTCP                     0
#define PPP_SUPPORT                    0
#define LWIP_PPP_API                   0

#define LWIP_STATS                     0
#define LWIP_STATS_DISPLAY             0
#define LWIP_DEBUG_TIMERNAMES          0
#define LWIP_NETIF_STATUS_CALLBACK     0
#define LWIP_NETIF_LINK_CALLBACK       0
#define LWIP_NETIF_REMOVE_CALLBACK     0
#define LWIP_NETIF_HOSTNAME            0
#define LWIP_NETIF_TX_SINGLE_PBUF      0
#define LWIP_CHECKSUM_CTRL_PER_NETIF   0

/* All lwIP allocations come from one kernel-owned heap.  Keeping the
 * allocator in the kernel (rather than the user libc heap) is important:
 * callbacks can run while a process is blocked in a syscall. */
#define MEM_SIZE                       (1024 * 1024)
#define MEM_ALIGNMENT                  8
#define MEM_USE_POOLS                  0
#define MEM_LIBC_MALLOC                0
#define MEM_CUSTOM_ALLOCATOR           0
#define MEMP_MEM_MALLOC                1
#define MEMP_USE_CUSTOM_POOLS          0
#define MEMP_NUM_PBUF                  32
#define MEMP_NUM_RAW_PCB               8
#define MEMP_NUM_UDP_PCB               8
#define MEMP_NUM_TCP_PCB               16
#define MEMP_NUM_TCP_PCB_LISTEN        4
#define MEMP_NUM_TCP_SEG               64
#define MEMP_NUM_SYS_TIMEOUT           16
#define MEMP_NUM_REASSDATA             0
#define MEMP_NUM_FRAG_PBUF             0
#define PBUF_POOL_SIZE                 64
#define PBUF_POOL_BUFSIZE              1536

#define TCP_MSS                        1460
#define TCP_WND                        8192
#define TCP_SND_BUF                    8192
#define TCP_SND_QUEUELEN               16
#define TCP_SNDLOWAT                   4096
#define TCP_SNDQUEUELOWAT              8
#define TCP_QUEUE_OOSEQ                0
#define LWIP_TCP_SACK_OUT              0
#define LWIP_WND_SCALE                 0
#define TCP_LISTEN_BACKLOG             0
#define LWIP_TCP_TIMESTAMPS            0
#define LWIP_TCP_KEEPALIVE             0

#define DNS_MAX_SERVERS                1
#define DNS_TABLE_SIZE                 4
#define DNS_MAX_NAME_LENGTH            256
#define DNS_MAX_RETRIES                2
#define DNS_LOCAL_HOSTLIST             0
#define LWIP_DNS_SUPPORT_MDNS_QUERIES  0

#endif
