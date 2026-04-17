#ifndef DILITHIUM_HW_H
#define DILITHIUM_HW_H

#include "xil_types.h"
#include "xparameters.h"

// ==============================================================
// 硬件基地址：请核对 Vivado Address Editor，如果不一致请修改
// ==============================================================
#define DILITHIUM_CTRL_BASE  0x43C00000  // 自定义 AXI 控制器基地址
#define PK_BRAM_BASE         0x42000000  // AXI BRAM Controller (PK)
#define SIG_BRAM_BASE        0x40000000  // AXI BRAM Controller (SIG)

// 寄存器偏移量
#define REG_CTRL_OFFSET      0x00 // bit0: i_start
#define REG_STATUS_OFFSET    0x04 // bit0: o_done, bit1: o_verify_success
#define REG_HASH_BASE_OFFSET 0x08 // i_M (Message Hash 起始地址)

// 验签函数声明 (参数全部改为 32-bit 字指针，避免字节转换)
int HW_Dilithium_Verify(const uint32_t* msg_hash,
                        const uint32_t* pk_data, uint32_t pk_len_words,
                        const uint32_t* sig_data, uint32_t sig_len_words);

#endif // DILITHIUM_HW_H
