#include "dilithium_hw.h"
#include "xil_io.h"
#include "xil_cache.h" // 引入 Cache 库
int HW_Dilithium_Verify(const uint32_t* msg_hash,
                        const uint32_t* pk_data, uint32_t pk_len_words,
                        const uint32_t* sig_data, uint32_t sig_len_words)
{
    uint32_t i;


    // 随便向 Hash 寄存器0 (偏移 0x08) 写入一个特征值
    Xil_Out32(DILITHIUM_CTRL_BASE + 0x08, 0xDEADBEEF);
    // 马上把它读回来
    uint32_t test_bus = Xil_In32(DILITHIUM_CTRL_BASE + 0x08);
    xil_printf("  -> [Debug] AXI Bus Test Read: 0x%08X\r\n", test_bus);
    xil_printf("  -> [Debug] 1. Writing PK to BRAM...\r\n");
    for(i = 0; i < pk_len_words; i++) {
        Xil_Out32(PK_BRAM_BASE + (i * 4), pk_data[i]);
    }

    xil_printf("  -> [Debug] 2. Writing SIG to BRAM...\r\n");
    for(i = 0; i < sig_len_words; i++) {
        Xil_Out32(SIG_BRAM_BASE + (i * 4), sig_data[i]);
    }

    xil_printf("  -> [Debug] 3. Writing Hash & Triggering Start...\r\n");
    for(i = 0; i < 8; i++) {
        Xil_Out32(DILITHIUM_CTRL_BASE + REG_HASH_BASE_OFFSET + (i * 4), msg_hash[i]);
    }
    // 测试 AXI 读通路是否正常
    uint32_t test_read = Xil_In32(DILITHIUM_CTRL_BASE + REG_STATUS_OFFSET);
    xil_printf("  -> [Debug] Initial Status Reg Value: 0x%08X\r\n", test_read);


    // 1. 【极度关键】强制将 CPU Cache 里的数据刷入物理 BRAM
    Xil_DCacheFlushRange(PK_BRAM_BASE, pk_len_words * 4);
    Xil_DCacheFlushRange(SIG_BRAM_BASE, sig_len_words * 4);

    // 2. 【回读测试】让 ARM 亲自读一下刚才写的 BRAM，看对不对
    xil_printf("  -> [Debug] Checking Physical BRAM Data...\r\n");
    uint32_t check_pk_0 = Xil_In32(PK_BRAM_BASE + 0);
    uint32_t check_pk_1 = Xil_In32(PK_BRAM_BASE + 4);

    xil_printf("     PK[0] Written: 0x%08X, Readback: 0x%08X\r\n", pk_data[0], check_pk_0);
    xil_printf("     PK[1] Written: 0x%08X, Readback: 0x%08X\r\n", pk_data[1], check_pk_1);

    if (check_pk_0 == 0x00000000 && pk_data[0] != 0x00000000) {
        xil_printf("  -> [FATAL] BRAM Readback Failed! It's all zeros!\r\n");
        return -1; // 提前退出，说明写入通道有大坑
    }

    xil_printf("  -> [Debug] BRAM Write Verified! Triggering Hardware...\r\n");


    // 产生启动脉冲
    Xil_Out32(DILITHIUM_CTRL_BASE + REG_CTRL_OFFSET, 0x01);

    xil_printf("  -> [Debug] 4. Waiting for hardware o_done...\r\n");
    uint32_t status;
        uint32_t timeout_cnt = 0;
        do {
            status = Xil_In32(DILITHIUM_CTRL_BASE + REG_STATUS_OFFSET);
            timeout_cnt++;
            if(timeout_cnt > 10000000) {
                // ★ 读取探针数据
                uint32_t stuck_pk_addr = Xil_In32(DILITHIUM_CTRL_BASE + 0x28);
                uint32_t stuck_sig_addr = Xil_In32(DILITHIUM_CTRL_BASE + 0x2C);

                xil_printf("  -> [Error] Hardware Timeout! State Machine stuck.\r\n");
                xil_printf("  -> [Probe] Stuck at PK Addr : %lu \r\n", stuck_pk_addr);
                xil_printf("  -> [Probe] Stuck at SIG Addr: %lu \r\n", stuck_sig_addr);
                return -1;
            }
        } while ((status & 0x01) == 0);

    xil_printf("  -> [Debug] 5. Hardware Finished!\r\n");
    int verify_success = (status >> 1) & 0x01;

    return verify_success;
}
