#include "bob_app.h"
#include "dilithium_hw.h"
#include "xil_printf.h"
#include <string.h>



// 32-bit Word 大小端强制翻转函数
uint32_t swap_endian_32(uint32_t val) {
    return ((val & 0x000000FF) << 24) |
           ((val & 0x0000FF00) <<  8) |
           ((val & 0x00FF0000) >>  8) |
           ((val & 0xFF000000) >> 24);
}


// 接收缓冲区与偏移量 (处理 TCP 分包)
uint32_t rx_buffer_words[EXPECTED_TOTAL_SIZE / 4];
// 创建一个 uint8_t 指针指向它，给 lwIP 接收字节流用
u8_t *rx_buffer = (u8_t *)rx_buffer_words;
u32_t rx_offset = 0;

BobState_t current_state = STATE_IDLE;
u8_t verify_result = 0;
struct tcp_pcb *connected_pcb = NULL;

// --- 1. TCP 接收回调函数 ---
err_t bob_recv_callback(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err) {
    if (p == NULL) {
        xil_printf("[Bob] Alice disconnected.\r\n");
        tcp_close(tpcb);
        tcp_recv(tpcb, NULL);
        connected_pcb = NULL;
        rx_offset = 0; // 清空接收状态
        return ERR_OK;
    }

    // 将收到的碎片数据拼接到全局大数组中
    if (rx_offset + p->len <= EXPECTED_TOTAL_SIZE) {
        memcpy(rx_buffer + rx_offset, p->payload, p->len);
        rx_offset += p->len;
    } else {
        xil_printf("[Bob] ERROR: Received more data than expected!\r\n");
    }

    tcp_recved(tpcb, p->len);
    pbuf_free(p);

    // 判断是否收齐了所有的 Msg + PK + Sig
    if (rx_offset == EXPECTED_TOTAL_SIZE) {
        xil_printf("[Bob] All data received (%lu bytes). Triggering Verification...\r\n", rx_offset);
        current_state = STATE_DATA_READY; // 触发状态机去验签
    }

    return ERR_OK;
}

// --- 2. 有新客户端连接时的回调 ---
err_t bob_accept_callback(void *arg, struct tcp_pcb *newpcb, err_t err) {
    xil_printf("[Bob] Alice connected to Server!\r\n");
    connected_pcb = newpcb;
    // 为这个连接绑定接收回调函数
    tcp_recv(newpcb, bob_recv_callback);
    rx_offset = 0;
    return ERR_OK;
}

// --- 3. 初始化 TCP Server ---
void setup_bob_server() {
    struct tcp_pcb *server_pcb = tcp_new();
    // 监听 8080 端口
    tcp_bind(server_pcb, IP_ADDR_ANY, 8080);
    server_pcb = tcp_listen(server_pcb);
    tcp_accept(server_pcb, bob_accept_callback);

    xil_printf("[Bob] TCP Server initialized, listening on port 8080...\r\n");
}

// --- 4. Bob 主状态机 ---
void bob_state_machine() {
	if (current_state == STATE_DATA_READY) {
	        xil_printf("[Bob] Extracting Data and calling PL Hardware...\r\n");

	        // 强转为 32-bit 指针
	        uint32_t *msg_ptr = (uint32_t *)rx_buffer;
	        uint32_t *pk_ptr  = (uint32_t *)(rx_buffer + MSG_SIZE);
	        uint32_t *sig_ptr = (uint32_t *)(rx_buffer + MSG_SIZE + PK_SIZE);

	        // ★ 绝对纯净的透传，不做任何字节和数组顺序的改变
	        xil_printf("\r\n====== [Bob Debug] Raw Payload Received ======\r\n");
	        xil_printf(" -> PK [First 2 Words]: 0x%08X, 0x%08X\r\n", pk_ptr[0], pk_ptr[1]);
	        xil_printf("==============================================\r\n");

	        // 调用你写的硬件验签函数
	        int res = HW_Dilithium_Verify(msg_ptr,
	                                      pk_ptr, PK_SIZE / 4,
	                                      sig_ptr, SIG_SIZE / 4);

        xil_printf("\r\n-------------------------------------------\r\n");
        if (res == 1) {
            xil_printf(" >>> VERIFICATION SUCCESS! (Pass) <<<\r\n");
            verify_result = 0x01;
        } else {
            xil_printf(" >>> VERIFICATION FAILED! (Fail) <<<\r\n");
            verify_result = 0x00;
        }
        xil_printf("-------------------------------------------\r\n");

        // 验签结束，准备把结果发回给 Alice
        current_state = STATE_SEND_RESULT;
    }
    else if (current_state == STATE_SEND_RESULT) {
        if (connected_pcb != NULL) {
            // 将 1 byte 的结果发回去
            err_t err = tcp_write(connected_pcb, &verify_result, 1, TCP_WRITE_FLAG_COPY);
            if (err == ERR_OK) {
                tcp_output(connected_pcb);
                xil_printf("[Bob] Verification result sent back to Alice.\r\n");

                // 重置状态，等待 Alice 的下一次签名请求
                rx_offset = 0;
                current_state = STATE_IDLE;
            } else {
                xil_printf("[Bob] TCP Write error: %d\r\n", err);
            }
        } else {
            current_state = STATE_IDLE; // 连接已断开，复位
        }
    }
}
