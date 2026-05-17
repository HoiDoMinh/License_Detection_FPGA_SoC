#include <stdio.h>
#include "platform.h"
#include "xil_printf.h"
#include "xparameters.h"
#include "xaxidma.h"
#include "xgpio.h"
#include "xil_cache.h"

#define DMA_DEV_ID   XPAR_AXIDMA_0_DEVICE_ID
#define GPIO_DEV_ID  XPAR_GPIO_0_DEVICE_ID

// Thử các địa chỉ BRAM phổ biến cho Virtex-7
// DMA đã được map đến axi_bram_ctrl_0 — chỉ cần tìm đúng địa chỉ
#define BRAM_BASE_TRY1  0xC0000000U
#define BRAM_BASE_TRY2  0x80000000U
#define BRAM_BASE_TRY3  0x40000000U  // ít khả năng vì dải này là peripheral

XAxiDma AxiDma;
XGpio   Gpio;

int init_peripherals() {
    XGpio_Initialize(&Gpio, GPIO_DEV_ID);
    XGpio_SetDataDirection(&Gpio, 1, 0x00000000);
    XGpio_DiscreteWrite(&Gpio, 1, 0x00000000);

    XAxiDma_Config *CfgPtr = XAxiDma_LookupConfig(DMA_DEV_ID);
    if (!CfgPtr) { xil_printf("DMA config not found\r\n"); return -1; }
    XAxiDma_CfgInitialize(&AxiDma, CfgPtr);
    XAxiDma_IntrDisable(&AxiDma, XAXIDMA_IRQ_ALL_MASK, XAXIDMA_DEVICE_TO_DMA);
    XAxiDma_IntrDisable(&AxiDma, XAXIDMA_IRQ_ALL_MASK, XAXIDMA_DMA_TO_DEVICE);
    return 0;
}

int test_dma_at_addr(u32 base) {
    u64 *buf = (u64*)base;

    xil_printf("\r\nTesting DMA at 0x%08x...\r\n", base);

    // CPU ghi pattern vào BRAM
    buf[0] = 0xDEADBEEFCAFEBABEULL;
    buf[1] = 0x0123456789ABCDEFULL;
    buf[2] = 0xFFFFFFFFFFFFFFFFULL;
    buf[3] = 0x0000000000000000ULL;

    Xil_DCacheFlushRange((UINTPTR)base, 64);

    // DMA đọc từ base, ghi vào base+0x1000
    u32 dst = base + 0x1000;
    Xil_DCacheInvalidateRange((UINTPTR)dst, 64);

    XAxiDma_Reset(&AxiDma);
    while (!XAxiDma_ResetIsDone(&AxiDma));

    int s;
    s = XAxiDma_SimpleTransfer(&AxiDma, (UINTPTR)dst, 32, XAXIDMA_DEVICE_TO_DMA);
    if (s != 0) { xil_printf("  S2MM setup failed=%d\r\n", s); return -1; }

    s = XAxiDma_SimpleTransfer(&AxiDma, (UINTPTR)base, 32, XAXIDMA_DMA_TO_DEVICE);
    if (s != 0) { xil_printf("  MM2S setup failed=%d\r\n", s); return -1; }

    volatile u32 t = 0;
    while (XAxiDma_Busy(&AxiDma, XAXIDMA_DMA_TO_DEVICE)) {
        if (++t > 5000000) {
            u32 sr = XAxiDma_ReadReg(AxiDma.RegBase, 0x04);
            xil_printf("  MM2S HUNG! SR=0x%08x\r\n", sr);
            return -1;
        }
    }
    xil_printf("  MM2S OK!\r\n");

    t = 0;
    while (XAxiDma_Busy(&AxiDma, XAXIDMA_DEVICE_TO_DMA)) {
        if (++t > 5000000) {
            xil_printf("  S2MM HUNG!\r\n");
            return -1;
        }
    }
    xil_printf("  S2MM OK!\r\n");

    // Verify: CPU đọc lại từ dst
    Xil_DCacheInvalidateRange((UINTPTR)dst, 64);
    u64 *out = (u64*)dst;

    xil_printf("  Verify:\r\n");
    xil_printf("    [0] expect=DEADBEEFCAFEBABE got=%08x%08x %s\r\n",
               (u32)(out[0]>>32), (u32)(out[0]&0xFFFFFFFF),
               (out[0] == 0xDEADBEEFCAFEBABEULL) ? "OK" : "FAIL");
    xil_printf("    [1] expect=0123456789ABCDEF got=%08x%08x %s\r\n",
               (u32)(out[1]>>32), (u32)(out[1]&0xFFFFFFFF),
               (out[1] == 0x0123456789ABCDEFULL) ? "OK" : "FAIL");

    if (out[0] == 0xDEADBEEFCAFEBABEULL && out[1] == 0x0123456789ABCDEFULL) {
        xil_printf("  *** ADDRESS 0x%08x IS CORRECT! ***\r\n", base);
        return 0;
    }
    xil_printf("  Data mismatch - địa chỉ sai\r\n");
    return -1;
}

int main() {
    xil_printf("\r\n=== BRAM Address Finder ===\r\n");
    init_peripherals();

    // Thử từng địa chỉ
    if (test_dma_at_addr(BRAM_BASE_TRY1) == 0) {
        xil_printf("\r\n>>> BRAM_BASE = 0x%08x <<<\r\n", BRAM_BASE_TRY1);
        xil_printf("Dùng địa chỉ này trong code Dilithium\r\n");
        goto done;
    }
    if (test_dma_at_addr(BRAM_BASE_TRY2) == 0) {
        xil_printf("\r\n>>> BRAM_BASE = 0x%08x <<<\r\n", BRAM_BASE_TRY2);
        goto done;
    }
    if (test_dma_at_addr(BRAM_BASE_TRY3) == 0) {
        xil_printf("\r\n>>> BRAM_BASE = 0x%08x <<<\r\n", BRAM_BASE_TRY3);
        goto done;
    }
    xil_printf("\r\nKhông tìm thấy. Chạy lệnh TCL:\r\n");
    xil_printf("  report_bd_addr_segs\r\n");
    xil_printf("và tìm dòng có 'axi_bram_ctrl_0'\r\n");

done:
    return 0;
}
