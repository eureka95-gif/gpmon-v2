/*
 * lwipopts.h — GPMon v2 lwIP configuration (DRAFT, UNVERIFIED — NOT BUILD-TESTED)
 *
 * Status 2026-11-29: ye file isliye likhi gayi kyunki CI Run #5 (aur local
 * build bhi) `lwipopts.h: No such file or directory` pe fail hota hai —
 * lwIP ka opt.h is file ko include karta hai, aur hamare project me ye
 * file thi hi nahi. Is file ko abhi tak BUILD NAHI kiya gaya hai: local
 * build is waqt ruka hua hai kyunki Bouffalo SDK clone pe execution-risk
 * check laga (parent agent se go-ahead milne ke baad hi SDK clone/build
 * dobara chalega). Isliye ye DRAFT hai — values lwIP 2.1.x ke defaults +
 * repo ke actual use (sockets, httpd CGI + POST, DHCP/DNS) se chuni gayi
 * hain, SDK ke lwip port se verify NAHI hui.
 *
 * Verify karne wali cheezein (pehle local build pe):
 *  1. Kya SDK ka lwIP component project root ki is file ko pick karta hai?
 *     (CMakeLists.txt me sdk_add_include_directories(.) hai, jo app ke
 *     liye root ko include path me dalta hai — SDK ke lwIP lib target ke
 *     liye bhi wahi path lagta hai ya nahi, ye build se pata chalega.
 *     Agar nahi, to file ko SDK ke lwIP include dir wali jagah par rakhna
 *     ya CMakeLists me explicit include dir add karna padega.)
 *  2. Kya SDK ka lwIP port httpd.c compile karta hai? (web.c ko
 *     lwip/apps/httpd.h chahiye — agar SDK me httpd app component off hai
 *     to alag error aayega.)
 *  3. DHCP: wifi_prov.c khud dhcp_* call nahi karta; SDK ka WiFi driver
 *     netif up hote hi dhcp_start karta hai (assumption — build + runtime
 *     pe verify karo). Agar driver static IP expect karta hai to
 *     LWIP_DHCP ko 0 karna padega.
 *
 * Tuning: BL602 chhota RAM wala chip hai — MEM_SIZE aur TCP buffers
 * chhote rakhe gaye hain. Ek hi TCP socket (gateway:9100) + ek httpd
 * connection ek saath chalta hai, isliye 4 TCP PCB kaafi hain.
 */

#ifndef GPMON_LWIPOPTS_H
#define GPMON_LWIPOPTS_H

/* --- OS / threading: FreeRTOS, lwIP ka apna tcpip thread chalta hai --- */
#define NO_SYS                          0
#define SYS_LIGHTWEIGHT_PROT            1
#define LWIP_TIMEVAL_PRIVATE            0   /* struct timeval newlib ke sys/time.h se aata hai; lwIP khud define kare to redefinition error (SDK port config bhi 0 karta hai) */

/* tcpip thread (sys_arch ke liye) */
#define TCPIP_THREAD_NAME               "tcpip"
#define TCPIP_THREAD_STACKSIZE          1024
#define TCPIP_THREAD_PRIO               5
#define TCPIP_MBOX_SIZE                 8
#define DEFAULT_THREAD_STACKSIZE        512
#define DEFAULT_THREAD_PRIO             5
#define DEFAULT_RAW_RECVMBOX_SIZE       8
#define DEFAULT_UDP_RECVMBOX_SIZE       8
#define DEFAULT_TCP_RECVMBOX_SIZE       8
#define DEFAULT_ACCEPTMBOX_SIZE         8

/* --- Core protocols --- */
#define LWIP_IPV4                       1
#define LWIP_IPV6                       0
#define LWIP_ARP                        1
#define LWIP_ICMP                       1
#define LWIP_RAW                        0
#define LWIP_UDP                        1
#define LWIP_TCP                        1
#define LWIP_DHCP                       1
#define LWIP_AUTOIP                     0
#define LWIP_DNS                        1
#define LWIP_IGMP                       0
#define LWIP_SNMP                       0

/* --- Sockets API (tcp_sender.c socket()/setsockopt() use karta hai) --- */
#define LWIP_SOCKET                     1
#define LWIP_NETCONN                    1
#define LWIP_COMPAT_SOCKETS             1
#define LWIP_SO_RCVTIMEO                1   /* tcp_sender 3s recv timeout */
#define LWIP_SO_SNDTIMEO                1
#define LWIP_SO_RCVBUF                  1
#define LWIP_SO_LINGER                  0
#define LWIP_TCP_KEEPALIVE              1
#define LWIP_SOCKET_OFFSET              0

/* --- httpd (web.c: httpd_init + CGI + POST) --- */
#define LWIP_HTTPD_CGI                  1
#define LWIP_HTTPD_SUPPORT_POST         1   /* /ota, /serverset, /wificonfig POST */
#define LWIP_HTTPD_DYNAMIC_HEADERS      1
#define LWIP_HTTPD_SUPPORT_REQUESTLIST  0
#define LWIP_HTTPD_SSI                  0

/* --- Memory: chhota rakha hai, BL602 RAM ke hisaab se --- */
#define MEM_ALIGNMENT                   4
#define MEM_SIZE                        (16 * 1024)
#define MEMP_NUM_PBUF                   16
#define MEMP_NUM_RAW_PCB                0
#define MEMP_NUM_UDP_PCB                4
#define MEMP_NUM_TCP_PCB                4
#define MEMP_NUM_TCP_PCB_LISTEN         2   /* httpd listen + 1 spare */
#define MEMP_NUM_TCP_SEG                16
#define MEMP_NUM_NETBUF                 4
#define MEMP_NUM_NETCONN                4
#define MEMP_NUM_TCPIP_MSG_API          8
#define MEMP_NUM_TCPIP_MSG_INPKT        8
#define PBUF_POOL_SIZE                  8
#define PBUF_POOL_BUFSIZE               512
#define PBUF_LINK_HLEN                  16

/* --- TCP tuning: 1 client socket + 1 httpd conn --- */
#define TCP_MSS                         1460
#define TCP_WND                         (2 * TCP_MSS)   /* PBUF pool se bada window lwIP sanity check fail karta hai: 8*(512-16-40)=3648 >= 2920 */
#define TCP_SND_BUF                     (2 * TCP_MSS)
#define TCP_SND_QUEUELEN                8
#define TCP_QUEUE_OOSEQ                 1   /* 0 rakhne par lwIP stats.c pcb->ooseq dhoondhta hai jo struct me hota hi nahi — SDK port config bhi 1 karta hai */
#define LWIP_STATS_DISPLAY              1   /* 0 rakhne par stats.h stats_display() ko empty macro bana deta hai, wifi4 adapter ke declaration se takrata hai */
#define LWIP_WND_SCALE                  0
#define TCP_TMR_INTERVAL                250
#define LWIP_TCP_TIMESTAMPS             0

/* --- Misc --- */
#define LWIP_PROVIDE_ERRNO              1   /* SDK port config bhi yahi karta hai: err.c ko ENOMEM etc. chahiye, newlib errno.h include nahi hota */
#define LWIP_STATS                      1   /* 0 rakhne par stats.h stats_display() ko empty macro bana deta hai, aur wifi4 adapter ka stats_display(void) declaration usse takrata hai — SDK port config bhi 1 karta hai */
#define LWIP_DEBUG                      0
#define LWIP_CHECKSUM_CTRL_PER_NETIF    0
#define LWIP_NETIF_HOSTNAME             0
#define LWIP_NETIF_API                  1   /* wifi_mgmr netifapi_* use karta hai; 0 rakhne par netifapi.c khali compile hota hai */
#define LWIP_NETIF_STATUS_CALLBACK      1   /* wifi netif up/down callback ke liye */
#define LWIP_ARP_QUEUEING               0
#define LWIP_ETHERNET                   1
#define ETH_PAD_SIZE                    0
#define LWIP_SINGLE_NETIF               0

#endif /* GPMON_LWIPOPTS_H */
