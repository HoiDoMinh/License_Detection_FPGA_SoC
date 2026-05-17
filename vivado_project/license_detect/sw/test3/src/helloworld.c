#include <stdio.h>
#include "platform.h"
#include "xil_printf.h"
#include "xparameters.h"
#include "xaxidma.h"
#include "xgpio.h"
#include "xil_cache.h"

#define DMA_DEV_ID       XPAR_AXIDMA_0_DEVICE_ID
#define GPIO_DEV_ID      XPAR_GPIO_0_DEVICE_ID
#define MAX_BUFFER_WORDS 2048
#define TIMEOUT_CYCLES   50000000UL

u64 input_buf[MAX_BUFFER_WORDS]  __attribute__((aligned(64)));
u64 output_buf[MAX_BUFFER_WORDS] __attribute__((aligned(64)));

XAxiDma AxiDma;
XGpio   Gpio;

// Hàm khởi tạo ngoại vi
int init_peripherals() {
    int Status;

    Status = XGpio_Initialize(&Gpio, GPIO_DEV_ID);
    if (Status != XST_SUCCESS) { xil_printf("GPIO Init Failed\r\n"); return XST_FAILURE; }
    XGpio_SetDataDirection(&Gpio, 1, 0x00000000);
    XGpio_DiscreteWrite(&Gpio, 1, 0x00000000);

    XAxiDma_Config *CfgPtr = XAxiDma_LookupConfig(DMA_DEV_ID);
    if (!CfgPtr) { xil_printf("No config found for DMA\r\n"); return XST_FAILURE; }

    Status = XAxiDma_CfgInitialize(&AxiDma, CfgPtr);
    if (Status != XST_SUCCESS) { xil_printf("DMA Init Failed\r\n"); return XST_FAILURE; }

    XAxiDma_IntrDisable(&AxiDma, XAXIDMA_IRQ_ALL_MASK, XAXIDMA_DEVICE_TO_DMA);
    XAxiDma_IntrDisable(&AxiDma, XAXIDMA_IRQ_ALL_MASK, XAXIDMA_DMA_TO_DEVICE);

    return XST_SUCCESS;
}

// Hàm Reset IP và DMA (Rất quan trọng khi chạy nhiều test liên tiếp)
void reset_system_state() {
    xil_printf("  -> Resetting DMA and IP Core...\r\n");
    XAxiDma_Reset(&AxiDma);
    while (!XAxiDma_ResetIsDone(&AxiDma)) { __asm__("nop"); }

    XGpio_DiscreteWrite(&Gpio, 1, 0x00000002); // Đưa IP vào trạng thái Reset
    for (volatile int i = 0; i < 1000; i++);
    XGpio_DiscreteWrite(&Gpio, 1, 0x00000000); // Nhả Reset IP
    for (volatile int i = 0; i < 1000; i++);
}

// =========================================================================
// TEST 1: GIẢ THUYẾT CORE BỊ NGƯỢC CỰC TÍNH RESET (ACTIVE LOW)
// =========================================================================
int test_1_active_low_reset(u32 ctrl_val, u16 in_words, u16 out_words) {
    xil_printf("\r\n[RUNNING TEST 1] - IP requires Active Low Reset\r\n");
    reset_system_state();

    // CỐ TÌNH GHI SOFT_RST = 1 VÀ GIỮ NGUYÊN (Nếu lõi là Active Low thì ghi 1 nó mới chạy)
    XGpio_DiscreteWrite(&Gpio, 1, 0x00000002);
    for (volatile int i = 0; i < 1000; i++);

    // Setup DMA
    XAxiDma_SimpleTransfer(&AxiDma, (UINTPTR)output_buf, out_words * 8, XAXIDMA_DEVICE_TO_DMA);
    XAxiDma_SimpleTransfer(&AxiDma, (UINTPTR)input_buf, in_words * 8, XAXIDMA_DMA_TO_DEVICE);

    // Pulse Start (nhưng vẫn giữ bit reset = 1)
    XGpio_DiscreteWrite(&Gpio, 1, ctrl_val | 0x00000003); // Bit 0 (Start) = 1, Bit 1 (Reset) = 1
    for (volatile int i = 0; i < 100; i++);
    XGpio_DiscreteWrite(&Gpio, 1, ctrl_val | 0x00000002); // Nhả Start, Giữ Reset

    return XAxiDma_Busy(&AxiDma, XAXIDMA_DMA_TO_DEVICE); // Trả về 1 nếu còn bận (treo), 0 nếu xong
}

// =========================================================================
// TEST 2: GIẢ THUYẾT CORE YÊU CẦU GIỮ TÍN HIỆU START Ở MỨC 1
// =========================================================================
int test_2_hold_start_high(u32 ctrl_val, u16 in_words, u16 out_words) {
    xil_printf("\r\n[RUNNING TEST 2] - IP requires Start signal held HIGH\r\n");
    reset_system_state();

    // Ghi cấu hình chuẩn
    XGpio_DiscreteWrite(&Gpio, 1, ctrl_val);

    // Setup DMA
    XAxiDma_SimpleTransfer(&AxiDma, (UINTPTR)output_buf, out_words * 8, XAXIDMA_DEVICE_TO_DMA);
    XAxiDma_SimpleTransfer(&AxiDma, (UINTPTR)input_buf, in_words * 8, XAXIDMA_DMA_TO_DEVICE);
    for (volatile int i = 0; i < 1000; i++);

    // GIỮ TÍN HIỆU START LÊN MỨC 1 VÀ KHÔNG KÉO XUỐNG NỮA
    XGpio_DiscreteWrite(&Gpio, 1, ctrl_val | 0x00000001);

    return XAxiDma_Busy(&AxiDma, XAXIDMA_DMA_TO_DEVICE);
}

// =========================================================================
// TEST 3: GIẢ THUYẾT FSM CẦN BẮN START TRƯỚC RỒI MỚI BẬT DMA
// =========================================================================
int test_3_start_before_dma(u32 ctrl_val, u16 in_words, u16 out_words) {
    xil_printf("\r\n[RUNNING TEST 3] - Send Start pulse before DMA transfers\r\n");
    reset_system_state();

    // Pulse Start TRƯỚC TIÊN
    XGpio_DiscreteWrite(&Gpio, 1, ctrl_val | 0x00000001);
    for (volatile int i = 0; i < 100; i++);
    XGpio_DiscreteWrite(&Gpio, 1, ctrl_val);

    // Setup DMA SAU ĐÓ
    XAxiDma_SimpleTransfer(&AxiDma, (UINTPTR)output_buf, out_words * 8, XAXIDMA_DEVICE_TO_DMA);
    XAxiDma_SimpleTransfer(&AxiDma, (UINTPTR)input_buf, in_words * 8, XAXIDMA_DMA_TO_DEVICE);

    return XAxiDma_Busy(&AxiDma, XAXIDMA_DMA_TO_DEVICE);
}

// Hàm Poll kết quả DMA với Timeout
void poll_dma_results(u16 expected_out_words) {
    volatile u32 timeout = 0;

    xil_printf("  Waiting MM2S... ");
    while (XAxiDma_Busy(&AxiDma, XAXIDMA_DMA_TO_DEVICE)) {
        if (++timeout >= TIMEOUT_CYCLES) {
            xil_printf("FAILED! (Hung at MM2S)\r\n");
            return;
        }
    }
    xil_printf("OK!\r\n");

    timeout = 0;
    xil_printf("  Waiting S2MM... ");
    while (XAxiDma_Busy(&AxiDma, XAXIDMA_DEVICE_TO_DMA)) {
        if (++timeout >= TIMEOUT_CYCLES) {
            xil_printf("FAILED! (Hung at S2MM waiting for TLAST)\r\n");
            return;
        }
    }
    xil_printf("OK!\r\n");

    Xil_DCacheInvalidateRange((UINTPTR)output_buf, (u32)expected_out_words * 8);
    xil_printf("  -> TEST PASSED! Output Data:\r\n");
    xil_printf("     Rho[0]: %08x%08x\r\n", (u32)(output_buf[0] >> 32), (u32)(output_buf[0] & 0xFFFFFFFF));
}

int main() {
    if (init_peripherals() != XST_SUCCESS) {
        xil_printf("\r\nSystem Halt.\r\n");
        return -1;
    }

    u16 in_words  = 4;
    u16 out_words = 476;
    u32 ctrl_val = 0;
    ctrl_val |= ((u32)out_words << 16) | ((u32)(2 & 0x7) << 4) | ((u32)(0 & 0x3) << 2);

    input_buf[0] = 0x0123456789ABCDEF; input_buf[1] = 0x0123456789ABCDEF;
    input_buf[2] = 0x0123456789ABCDEF; input_buf[3] = 0x0123456789ABCDEF;
    Xil_DCacheFlushRange((UINTPTR)input_buf,  (u32)in_words * 8);

    char cmd;
    while (1) {
        xil_printf("\r\n=========================================\r\n");
        xil_printf("   DILITHIUM HARDWARE DEBUG MENU\r\n");
        xil_printf("=========================================\r\n");
        xil_printf("Press 1: Test IP with Active Low Reset\r\n");
        xil_printf("Press 2: Test IP with Start Held High\r\n");
        xil_printf("Press 3: Test Start Pulse BEFORE DMA\r\n");
        xil_printf("Press 4: Reset DMA engine and Core\r\n");
        xil_printf("Waiting for input...\r\n");

        cmd = inbyte();

        if (cmd == '1') {
            test_1_active_low_reset(ctrl_val, in_words, out_words);
            poll_dma_results(out_words);
        }
        else if (cmd == '2') {
            test_2_hold_start_high(ctrl_val, in_words, out_words);
            poll_dma_results(out_words);
        }
        else if (cmd == '3') {
            test_3_start_before_dma(ctrl_val, in_words, out_words);
            poll_dma_results(out_words);
        }
        else if (cmd == '4') {
            reset_system_state();
            xil_printf("System Cleaned.\r\n");
        }
    }

    return 0;
}
