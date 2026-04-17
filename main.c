#include "bob_app.h" // [新增]
#include <stdio.h>
#include "xparameters.h"
#include "netif/xadapter.h"
#include "platform.h"
#include "platform_config.h"
#if defined (__arm__) || defined(__aarch64__)
#include "xil_printf.h"
#endif
#include "lwip/tcp.h"
#include "xil_cache.h"

// void print_app_header(); // [注释掉]
// int start_application(); // [注释掉]
// int transfer_data();     // [注释掉]
void tcp_fasttmr(void);
void tcp_slowtmr(void);
void lwip_init();

extern volatile int TcpFastTmrFlag;
extern volatile int TcpSlowTmrFlag;
static struct netif server_netif;
struct netif *echo_netif;

int main()
{
	ip_addr_t ipaddr, netmask, gw;
	unsigned char mac_ethernet_address[] = { 0x00, 0x0a, 0x35, 0x00, 0x01, 0x02 };

	echo_netif = &server_netif;
	init_platform();

	/* initialize IP addresses to be used */
	// Bob 端保持 192.168.1.10
	IP4_ADDR(&ipaddr,  192, 168,   1, 10);
	IP4_ADDR(&netmask, 255, 255, 255,  0);
	IP4_ADDR(&gw,      192, 168,   1,  1);

    xil_printf("\r\n========================================\r\n");
    xil_printf("   Bob: Dilithium HW/SW TCP Server      \r\n");
    xil_printf("========================================\r\n");

	lwip_init();

	if (!xemac_add(echo_netif, &ipaddr, &netmask,
						&gw, mac_ethernet_address,
						PLATFORM_EMAC_BASEADDR)) {
		xil_printf("Error adding N/W interface\n\r");
		return -1;
	}

	netif_set_default(echo_netif);
	platform_enable_interrupts();
	netif_set_up(echo_netif);

	xil_printf("Board IP: 192.168.1.10\r\n");

	// [修改] 启动 Bob 的 Server 初始化
	// start_application();
	setup_bob_server();

	/* receive and process packets */
	while (1) {
		if (TcpFastTmrFlag) {
			tcp_fasttmr();
			TcpFastTmrFlag = 0;
		}
		if (TcpSlowTmrFlag) {
			tcp_slowtmr();
			TcpSlowTmrFlag = 0;
		}

		xemacif_input(echo_netif);

		// [修改] 执行 Bob 状态机
		// transfer_data();
        bob_state_machine();
	}
	cleanup_platform();
	return 0;
}
