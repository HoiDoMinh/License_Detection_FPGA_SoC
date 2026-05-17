/*
#include <stdio.h>
#include "platform.h"
#include "xil_printf.h"
#include "xparameters.h"
#include "xaxidma.h"
#include "xgpio.h"
#include "xil_cache.h"
#include "ff.h"
#include "xil_printf.h"

// ============================================================
// MEMORY LAYOUT (BRAM 8KB = 0xC0000000 ~ 0xC0001FFF)
// input_buf:  32 bytes  @ 0xC0000000
// output_buf: 3808 bytes @ 0xC0000100
// ============================================================
#define BRAM_BASE        XPAR_AXI_BRAM_CTRL_0_S_AXI_BASEADDR
#define INPUT_BUF_ADDR   (BRAM_BASE + 0x0000U)
#define OUTPUT_BUF_ADDR  (BRAM_BASE + 0x0100U)

#define DMA_DEV_ID      XPAR_AXIDMA_0_DEVICE_ID
#define GPIO_DEV_ID     XPAR_GPIO_0_DEVICE_ID
#define TIMEOUT_MM2S    50000000UL
#define TIMEOUT_S2MM    200000000UL

// ============================================================
// CẬP NHẬT LẠI OFFSET THEO ĐÚNG FSM CỦA HARDWARE
// Thứ tự phần cứng xuất ra: Rho -> K -> S1 -> S2 -> T1 -> T0 -> TR
// ============================================================
#define WORDS_RHO   4    // 32 bytes
#define WORDS_K     4    // 32 bytes
#define WORDS_S1    48   // 384 bytes
#define WORDS_S2    48   // 384 bytes
#define WORDS_T1    160  // 1280 bytes
#define WORDS_T0    208  // 1664 bytes
#define WORDS_TR    4    // 32 bytes
#define WORDS_TOTAL 476  // Tổng: 476 words

// Offset trỏ chính xác vào mảng RAM
#define OFF_RHO   0
#define OFF_K     (OFF_RHO + WORDS_RHO)    // 0 + 4 = 4
#define OFF_S1    (OFF_K   + WORDS_K)      // 4 + 4 = 8
#define OFF_S2    (OFF_S1  + WORDS_S1)     // 8 + 48 = 56
#define OFF_T1    (OFF_S2  + WORDS_S2)     // 56 + 48 = 104
#define OFF_T0    (OFF_T1  + WORDS_T1)     // 104 + 160 = 264
#define OFF_TR    (OFF_T0  + WORDS_T0)     // 264 + 208 = 472
// 472 + 4 (của TR) = 476. Khớp hoàn hảo!

XAxiDma AxiDma;
XGpio   Gpio;

int init_peripherals() {
    int Status;
    Status = XGpio_Initialize(&Gpio, GPIO_DEV_ID);
    if (Status != XST_SUCCESS) { xil_printf("GPIO Init Failed\r\n"); return XST_FAILURE; }
    XGpio_SetDataDirection(&Gpio, 1, 0x00000000);
    XGpio_DiscreteWrite(&Gpio, 1, 0x00000000);

    XAxiDma_Config *CfgPtr = XAxiDma_LookupConfig(DMA_DEV_ID);
    if (!CfgPtr) { xil_printf("DMA config not found\r\n"); return XST_FAILURE; }
    Status = XAxiDma_CfgInitialize(&AxiDma, CfgPtr);
    if (Status != XST_SUCCESS) { xil_printf("DMA Init Failed\r\n"); return XST_FAILURE; }
    XAxiDma_IntrDisable(&AxiDma, XAXIDMA_IRQ_ALL_MASK, XAXIDMA_DEVICE_TO_DMA);
    XAxiDma_IntrDisable(&AxiDma, XAXIDMA_IRQ_ALL_MASK, XAXIDMA_DMA_TO_DEVICE);
    xil_printf("Init OK\r\n");
    return XST_SUCCESS;
}

void reset_system(u32 ctrl_val) {
    XAxiDma_Reset(&AxiDma);
    while (!XAxiDma_ResetIsDone(&AxiDma));
    XGpio_DiscreteWrite(&Gpio, 1, 0x00000002);
    for (volatile int i = 0; i < 5000; i++);
    XGpio_DiscreteWrite(&Gpio, 1, ctrl_val);
    for (volatile int i = 0; i < 5000; i++);
}

int dilithium_run(u8 mode, u8 sec_lvl, u16 input_words, u16 expected_out_words) {
    int Status;
    volatile u32 timeout;

    u32 ctrl_val = 0;
    ctrl_val |= ((u32)expected_out_words << 16);
    ctrl_val |= ((u32)(sec_lvl & 0x7) << 4);
    ctrl_val |= ((u32)(mode    & 0x3) << 2);

    Xil_DCacheFlushRange((UINTPTR)INPUT_BUF_ADDR,  (u32)input_words * 8);
    Xil_DCacheInvalidateRange((UINTPTR)OUTPUT_BUF_ADDR, (u32)expected_out_words * 8);

    reset_system(ctrl_val);

    Status = XAxiDma_SimpleTransfer(&AxiDma, (UINTPTR)OUTPUT_BUF_ADDR,
                                    (u32)expected_out_words * 8, XAXIDMA_DEVICE_TO_DMA);
    if (Status != XST_SUCCESS) { xil_printf("S2MM setup failed\r\n"); return XST_FAILURE; }

    XGpio_DiscreteWrite(&Gpio, 1, ctrl_val | 0x1);
    for (volatile int i = 0; i < 200; i++) { __asm__("nop"); }
    XGpio_DiscreteWrite(&Gpio, 1, ctrl_val);
    for (volatile int i = 0; i < 10000; i++) { __asm__("nop"); }

    Status = XAxiDma_SimpleTransfer(&AxiDma, (UINTPTR)INPUT_BUF_ADDR,
                                    (u32)input_words * 8, XAXIDMA_DMA_TO_DEVICE);
    if (Status != XST_SUCCESS) { xil_printf("MM2S setup failed\r\n"); return XST_FAILURE; }

    timeout = 0;
    while (XAxiDma_Busy(&AxiDma, XAXIDMA_DMA_TO_DEVICE)) {
        if (++timeout >= TIMEOUT_MM2S) {
            xil_printf("ERROR: MM2S hung!\r\n"); return XST_FAILURE;
        }
    }

    timeout = 0;
    while (XAxiDma_Busy(&AxiDma, XAXIDMA_DEVICE_TO_DMA)) {
        if (++timeout >= TIMEOUT_S2MM) {
            xil_printf("ERROR: S2MM hung!\r\n"); return XST_FAILURE;
        }
    }

    Xil_DCacheInvalidateRange((UINTPTR)OUTPUT_BUF_ADDR, (u32)expected_out_words * 8);
    return XST_SUCCESS;
}

// In hex một vùng nhớ liên tiếp
void print_hex_words(const char *label, volatile u64 *buf, int offset, int nwords) {
    xil_printf("%s (%d bytes):\r\n", label, nwords * 8);
    for (int i = 0; i < nwords; i++) {
        // In 4 word mỗi dòng
        if (i % 4 == 0) xil_printf("  ");
        xil_printf("%08x%08x",
                   (u32)(buf[offset + i] >> 32),
                   (u32)(buf[offset + i] & 0xFFFFFFFF));
        if (i % 4 == 3 || i == nwords - 1) xil_printf("\r\n");
        else xil_printf(" ");
    }
}

int main() {
    xil_printf("\r\n========================================\r\n");
    xil_printf("  Dilithium2 KeyGen Hardware Accelerator\r\n");
    xil_printf("========================================\r\n");

    if (init_peripherals() != XST_SUCCESS) {
        xil_printf("System Halt.\r\n");
        return -1;
    }

    volatile u64 *input_buf  = (volatile u64*)INPUT_BUF_ADDR;
    volatile u64 *output_buf = (volatile u64*)OUTPUT_BUF_ADDR;

    // --------------------------------------------------------
    // Ghi seed vào BRAM
    // Seed: 7C9935A0B07694AA0C6D10E4DB6B1ADD2FD81A25CCB148032DCD739936737F2D
    // --------------------------------------------------------
    input_buf[0] = 0x7C9935A0B07694AAULL;
    input_buf[1] = 0x0C6D10E4DB6B1ADDULL;
    input_buf[2] = 0x2FD81A25CCB14803ULL;
    input_buf[3] = 0x2DCD739936737F2DULL;
    Xil_DCacheFlushRange((UINTPTR)INPUT_BUF_ADDR, 32);

    xil_printf("\r\n[INPUT SEED - 256 bit]\r\n");
    xil_printf("  ");
    for (int i = 0; i < 4; i++)
        xil_printf("%08x%08x", (u32)(input_buf[i]>>32), (u32)(input_buf[i]&0xFFFFFFFF));
    xil_printf("\r\n");

    // --------------------------------------------------------
    // Chạy KeyGen
    // --------------------------------------------------------
    xil_printf("\r\n[RUNNING KeyGen...]\r\n");
    int ret = dilithium_run(0, 2, 4, WORDS_TOTAL);
    if (ret != XST_SUCCESS) {
        xil_printf("KeyGen FAILED.\r\n");
        return -1;
    }
    xil_printf("KeyGen OK!\r\n");

    xil_printf("\r\n========================================\r\n");
        xil_printf("  KEYGEN OUTPUT SAMPLES (8 Bytes each)\r\n");
        xil_printf("========================================\r\n");

        xil_printf("\r\n[PUBLIC KEY]\r\n");
        xil_printf("--- rho (Original: %d bytes) ---\r\n", WORDS_RHO * 8);
        print_hex_words("rho snippet", output_buf, OFF_RHO, 1); // Truyền số 1 vào đây để chỉ in 1 word

        xil_printf("--- t1 (Original: %d bytes) ---\r\n", WORDS_T1 * 8);
        print_hex_words("t1 snippet", output_buf, OFF_T1, 1);

        xil_printf("\r\n[SECRET KEY]\r\n");
        xil_printf("--- rho (Original: %d bytes) ---\r\n", WORDS_RHO * 8);
        print_hex_words("rho snippet", output_buf, OFF_RHO, 1);

        xil_printf("--- K (Original: %d bytes) ---\r\n", WORDS_K * 8);
        print_hex_words("K snippet", output_buf, OFF_K, 1);

        xil_printf("--- tr (Original: %d bytes) ---\r\n", WORDS_TR * 8);
        print_hex_words("tr snippet", output_buf, OFF_TR, 1);

        xil_printf("--- s1 (Original: %d bytes) ---\r\n", WORDS_S1 * 8);
        print_hex_words("s1 snippet", output_buf, OFF_S1, 1); // OFF_S1 lúc này là 12

        xil_printf("--- s2 (Original: %d bytes) ---\r\n", WORDS_S2 * 8);
        print_hex_words("s2 snippet", output_buf, OFF_S2, 1); // OFF_S2 lúc này là 60 (CHÍNH XÁC!)

        xil_printf("--- t0 (Original: %d bytes) ---\r\n", WORDS_T0 * 8);
        print_hex_words("t0 snippet", output_buf, OFF_T0, 1);

        xil_printf("\r\n========================================\r\n");
        xil_printf("  DONE\r\n");
        xil_printf("========================================\r\n");
    return 0;
}
*/

#include <stdio.h>
#include "platform.h"
#include "xil_printf.h"
#include "xparameters.h"
#include "xaxidma.h"
#include "xgpio.h"
#include "xil_cache.h"

// ============================================================
// MEMORY LAYOUT (BRAM 8KB = 0xC0000000 ~ 0xC0001FFF)
// ============================================================
#define BRAM_BASE        XPAR_AXI_BRAM_CTRL_0_S_AXI_BASEADDR
#define INPUT_BUF_ADDR   (BRAM_BASE + 0x0000U)
#define OUTPUT_BUF_ADDR  (BRAM_BASE + 0x0100U)

#define DMA_DEV_ID      XPAR_AXIDMA_0_DEVICE_ID
#define GPIO_DEV_ID     XPAR_GPIO_0_DEVICE_ID
#define TIMEOUT_MM2S    50000000UL
#define TIMEOUT_S2MM    200000000UL

// ============================================================
// OFFSET THEO ĐÚNG FSM CỦA HARDWARE
// Thứ tự xuất ra: Rho -> K -> S1 -> S2 -> T1 -> T0 -> TR
// ============================================================
#define WORDS_RHO   4    // 32 bytes
#define WORDS_K     4    // 32 bytes
#define WORDS_S1    48   // 384 bytes
#define WORDS_S2    48   // 384 bytes
#define WORDS_T1    160  // 1280 bytes
#define WORDS_T0    208  // 1664 bytes
#define WORDS_TR    4    // 32 bytes
#define WORDS_TOTAL 476  // Tổng: 476 words

#define OFF_RHO   0
#define OFF_K     (OFF_RHO + WORDS_RHO)    // 4
#define OFF_S1    (OFF_K   + WORDS_K)      // 8
#define OFF_S2    (OFF_S1  + WORDS_S1)     // 56
#define OFF_T1    (OFF_S2  + WORDS_S2)     // 104
#define OFF_T0    (OFF_T1  + WORDS_T1)     // 264
#define OFF_TR    (OFF_T0  + WORDS_T0)     // 472

XAxiDma AxiDma;
XGpio   Gpio;

int init_peripherals() {
    int Status;
    Status = XGpio_Initialize(&Gpio, GPIO_DEV_ID);
    if (Status != XST_SUCCESS) return XST_FAILURE;
    XGpio_SetDataDirection(&Gpio, 1, 0x00000000);
    XGpio_DiscreteWrite(&Gpio, 1, 0x00000000);

    XAxiDma_Config *CfgPtr = XAxiDma_LookupConfig(DMA_DEV_ID);
    if (!CfgPtr) return XST_FAILURE;
    Status = XAxiDma_CfgInitialize(&AxiDma, CfgPtr);
    if (Status != XST_SUCCESS) return XST_FAILURE;
    XAxiDma_IntrDisable(&AxiDma, XAXIDMA_IRQ_ALL_MASK, XAXIDMA_DEVICE_TO_DMA);
    XAxiDma_IntrDisable(&AxiDma, XAXIDMA_IRQ_ALL_MASK, XAXIDMA_DMA_TO_DEVICE);

    return XST_SUCCESS;
}

void reset_system(u32 ctrl_val) {
    XAxiDma_Reset(&AxiDma);
    while (!XAxiDma_ResetIsDone(&AxiDma));
    XGpio_DiscreteWrite(&Gpio, 1, 0x00000002);
    for (volatile int i = 0; i < 5000; i++);
    XGpio_DiscreteWrite(&Gpio, 1, ctrl_val);
    for (volatile int i = 0; i < 5000; i++);
}

int dilithium_run(u8 mode, u8 sec_lvl, u16 input_words, u16 expected_out_words) {
    int Status;
    volatile u32 timeout;

    u32 ctrl_val = 0;
    ctrl_val |= ((u32)expected_out_words << 16);
    ctrl_val |= ((u32)(sec_lvl & 0x7) << 4);
    ctrl_val |= ((u32)(mode    & 0x3) << 2);

    Xil_DCacheFlushRange((UINTPTR)INPUT_BUF_ADDR,  (u32)input_words * 8);
    Xil_DCacheInvalidateRange((UINTPTR)OUTPUT_BUF_ADDR, (u32)expected_out_words * 8);

    reset_system(ctrl_val);

    Status = XAxiDma_SimpleTransfer(&AxiDma, (UINTPTR)OUTPUT_BUF_ADDR,
                                    (u32)expected_out_words * 8, XAXIDMA_DEVICE_TO_DMA);
    if (Status != XST_SUCCESS) return XST_FAILURE;

    XGpio_DiscreteWrite(&Gpio, 1, ctrl_val | 0x1);
    for (volatile int i = 0; i < 200; i++) { __asm__("nop"); }
    XGpio_DiscreteWrite(&Gpio, 1, ctrl_val);
    for (volatile int i = 0; i < 10000; i++) { __asm__("nop"); }

    Status = XAxiDma_SimpleTransfer(&AxiDma, (UINTPTR)INPUT_BUF_ADDR,
                                    (u32)input_words * 8, XAXIDMA_DMA_TO_DEVICE);
    if (Status != XST_SUCCESS) return XST_FAILURE;

    timeout = 0;
    while (XAxiDma_Busy(&AxiDma, XAXIDMA_DMA_TO_DEVICE)) {
        if (++timeout >= TIMEOUT_MM2S) return XST_FAILURE;
    }

    timeout = 0;
    while (XAxiDma_Busy(&AxiDma, XAXIDMA_DEVICE_TO_DMA)) {
        if (++timeout >= TIMEOUT_S2MM) return XST_FAILURE;
    }

    Xil_DCacheInvalidateRange((UINTPTR)OUTPUT_BUF_ADDR, (u32)expected_out_words * 8);
    return XST_SUCCESS;
}

// ============================================================
// HÀM GHI DỮ LIỆU BẰNG SEMIHOSTING
// Dùng hàm C tiêu chuẩn (fopen, fprintf, fclose)
// ============================================================
void dump_to_file_semihosting(const char* filename, volatile u64 *buf, int offset, int nwords) {
    FILE *f = fopen(filename, "w");
    if (f == NULL) {
        xil_printf("  -> LOI: Khong the tao file %s qua Semihosting!\r\n", filename);
        return;
    }

    for (int i = 0; i < nwords; i++) {
        fprintf(f, "%08x%08x\n",
                (u32)(buf[offset + i] >> 32),
                (u32)(buf[offset + i] & 0xFFFFFFFF));
    }

    fclose(f);
    xil_printf("  -> Da ghi thanh cong %d words ra file %s\r\n", nwords, filename);
}

int main() {
    xil_printf("\r\n========================================\r\n");
    xil_printf("  Dilithium2 KeyGen (Semihosting Mode)\r\n");
    xil_printf("========================================\r\n");

    if (init_peripherals() != XST_SUCCESS) {
        xil_printf("System Halt.\r\n");
        return -1;
    }

    volatile u64 *input_buf  = (volatile u64*)INPUT_BUF_ADDR;
    volatile u64 *output_buf = (volatile u64*)OUTPUT_BUF_ADDR;

    // Ghi seed vào BRAM
    input_buf[0] = 0x7C9935A0B07694AAULL;
    input_buf[1] = 0x0C6D10E4DB6B1ADDULL;
    input_buf[2] = 0x2FD81A25CCB14803ULL;
    input_buf[3] = 0x2DCD739936737F2DULL;
    Xil_DCacheFlushRange((UINTPTR)INPUT_BUF_ADDR, 32);

    xil_printf("\r\n[RUNNING KeyGen...]\r\n");
    int ret = dilithium_run(0, 2, 4, WORDS_TOTAL);
    if (ret != XST_SUCCESS) {
        xil_printf("KeyGen FAILED.\r\n");
        return -1;
    }
    xil_printf("KeyGen OK! Bat dau dump file xuong may tinh PC...\r\n\r\n");

    // ========================================================
    // DUMP FILE TRỰC TIẾP LÊN MÁY TÍNH QUA JTAG
    // ========================================================

    dump_to_file_semihosting("s1_out.txt", output_buf, OFF_S1, WORDS_S1);
    dump_to_file_semihosting("s2_out.txt", output_buf, OFF_S2, WORDS_S2);
    dump_to_file_semihosting("t1_out.txt", output_buf, OFF_T1, WORDS_T1);
    dump_to_file_semihosting("t0_out.txt", output_buf, OFF_T0, WORDS_T0);

    // Xuất file tổng để back-up
    dump_to_file_semihosting("all_output.txt", output_buf, 0, WORDS_TOTAL);

    xil_printf("\r\n========================================\r\n");
    xil_printf("  HOAN THANH GHI FILE!\r\n");
    xil_printf("========================================\r\n");
    return 0;
}
