#ifndef BOB_APP_H
#define BOB_APP_H

#include "lwip/tcp.h"
#include "xil_types.h"

// ⚠️ 极度关键：这里的长度必须与 Alice 端完全一致！
// 根据你 TEST_PK_SIG_DATA 的数组长度 (941 words) 推算：
// PK = 328 words (1312 Bytes)
// SIG = 941 - 328 = 613 words (2452 Bytes)
#define MSG_SIZE        32
#define PK_SIZE         1312
#define SIG_SIZE        2420  // 请确保 Alice 端的 SIG_SIZE 也是 2452

// 期望接收的总字节数 (3796 字节)
#define EXPECTED_TOTAL_SIZE (MSG_SIZE + PK_SIZE + SIG_SIZE)

// 状态机
typedef enum {
    STATE_IDLE,
    STATE_DATA_READY,
    STATE_SEND_RESULT
} BobState_t;

void setup_bob_server(void);
void bob_state_machine(void);

#endif /* BOB_APP_H */
