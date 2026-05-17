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
#define TIMEOUT_CYCLES   100000000UL  // ~1 giây ở 100MHz

u64 input_buf[MAX_BUFFER_WORDS]  __attribute__((aligned(64)));
u64 output_buf[MAX_BUFFER_WORDS] __attribute__((aligned(64)));

XAxiDma AxiDma;
XGpio   Gpio;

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

    xil_printf("Peripherals Init Successful!\r\n");
    return XST_SUCCESS;
}

int dilithium_run(u8 mode, u8 sec_lvl, u16 input_words, u16 expected_out_words) {
    int Status;
    volatile u32 timeout;
    volatile int i;

    Xil_DCacheFlushRange((UINTPTR)input_buf,  (u32)input_words * 8);
    Xil_DCacheInvalidateRange((UINTPTR)output_buf, (u32)expected_out_words * 8);

    u32 ctrl_val = 0;
    ctrl_val |= ((u32)expected_out_words << 16);
    ctrl_val |= ((u32)(sec_lvl & 0x7) << 4);
    ctrl_val |= ((u32)(mode   & 0x3) << 2);

    // Ghi rst=1 trước để đảm bảo core sạch trạng thái
    XGpio_DiscreteWrite(&Gpio, 1, 0x00000002); // soft_rst=1
    for (i = 0; i < 1000; i++) { __asm__("nop"); }
    XGpio_DiscreteWrite(&Gpio, 1, 0x00000000); // rst=0
    for (i = 0; i < 1000; i++) { __asm__("nop"); }

    xil_printf("Step 1: ctrl_val=0x%08x\r\n", ctrl_val);
    XGpio_DiscreteWrite(&Gpio, 1, ctrl_val);

    // S2MM trước
    Status = XAxiDma_SimpleTransfer(&AxiDma, (UINTPTR)output_buf,
                                    (u32)expected_out_words * 8,
                                    XAXIDMA_DEVICE_TO_DMA);
    xil_printf("Step 2: S2MM setup status=%d\r\n", Status);
    if (Status != XST_SUCCESS) return XST_FAILURE;

    // MM2S sau
    Status = XAxiDma_SimpleTransfer(&AxiDma, (UINTPTR)input_buf,
                                    (u32)input_words * 8,
                                    XAXIDMA_DMA_TO_DEVICE);
    xil_printf("Step 3: MM2S setup status=%d\r\n", Status);
    if (Status != XST_SUCCESS) return XST_FAILURE;

    // Đợi vài cycle cho MM2S thực sự bắt đầu đẩy data
    for (i = 0; i < 1000; i++) { __asm__("nop"); }

    // Pulse start
    XGpio_DiscreteWrite(&Gpio, 1, ctrl_val | 0x00000001);
    for (i = 0; i < 100; i++) { __asm__("nop"); }
    XGpio_DiscreteWrite(&Gpio, 1, ctrl_val);
    xil_printf("Step 4: start pulsed\r\n");

    // Poll MM2S trước — nếu MM2S xong mà S2MM chưa xong thì lỗi ở output side
    xil_printf("Waiting MM2S...\r\n");
    timeout = 0;
    while (XAxiDma_Busy(&AxiDma, XAXIDMA_DMA_TO_DEVICE)) {
        if (++timeout >= 50000000UL) {
            xil_printf("ERROR: MM2S hung! Core not accepting input.\r\n");
            xil_printf("  Check: core_ready_i wiring, aresetn, ctrl_reg port\r\n");
            return XST_FAILURE;
        }
    }
    xil_printf("MM2S done (cycles=%u)\r\n", timeout);

    // Bây giờ poll S2MM
    xil_printf("Waiting S2MM...\r\n");
    timeout = 0;
    while (XAxiDma_Busy(&AxiDma, XAXIDMA_DEVICE_TO_DMA)) {
        if (++timeout >= 100000000UL) {
            xil_printf("ERROR: S2MM hung! TLAST never came.\r\n");
            xil_printf("  expected_out_words=%d, check TLAST logic\r\n", expected_out_words);
            return XST_FAILURE;
        }
    }
    xil_printf("S2MM done (cycles=%u)\r\n", timeout);

    Xil_DCacheInvalidateRange((UINTPTR)output_buf, (u32)expected_out_words * 8);
    return XST_SUCCESS;
}

int main() {
    xil_printf("\r\n=== Dilithium Hardware Test ===\r\n");

    if (init_peripherals() != XST_SUCCESS) {
        xil_printf("System Halt.\r\n");
        return -1;
    }

    u16 in_words  = 4;    // 256-bit seed = 4 x 64-bit words
    u16 out_words = 476;  // KeyGen Level 2 output

    input_buf[0] = 0x0123456789ABCDEF;
    input_buf[1] = 0x0123456789ABCDEF;
    input_buf[2] = 0x0123456789ABCDEF;
    input_buf[3] = 0x0123456789ABCDEF;

    // --- BẮT ĐẦU ĐIỂM DỪNG ILA ---
    xil_printf("\r\n[ILA DEBUG] He thong da hoan tat khoi tao.\r\n");
    xil_printf("[ILA DEBUG] Vui long thao tac tren Vivado Hardware Manager:\r\n");
    xil_printf("  1. Dat Trigger: SLOT_0_AXIS_tvalid == 1\r\n");
    xil_printf("  2. Nhan nut 'Run Trigger' (>>).\r\n");
    xil_printf("[ILA DEBUG] Sau khi ILA bao 'Waiting for Trigger', go phim 's' vao day de tiep tuc...\r\n");

    char c;
    do {
        c = inbyte(); // Hàm này sẽ chặn (block) chương trình lại cho đến khi có ký tự từ UART
    } while (c != 's');

    xil_printf("\r\n[ILA DEBUG] Da nhan duoc lenh. Phat dong Hardware!\r\n");
    // --- KẾT THÚC ĐIỂM DỪNG ILA ---

    int ret = dilithium_run(0, 2, in_words, out_words);
    if (ret != XST_SUCCESS) {
        xil_printf("Dilithium run FAILED.\r\n");
        return -1;
    }

    xil_printf("Rho[0]: %08x%08x\r\n",
               (u32)(output_buf[0] >> 32), (u32)(output_buf[0] & 0xFFFFFFFF));
    xil_printf("Rho[1]: %08x%08x\r\n",
               (u32)(output_buf[1] >> 32), (u32)(output_buf[1] & 0xFFFFFFFF));
    xil_printf("Rho[2]: %08x%08x\r\n",
               (u32)(output_buf[2] >> 32), (u32)(output_buf[2] & 0xFFFFFFFF));
    xil_printf("Rho[3]: %08x%08x\r\n",
               (u32)(output_buf[3] >> 32), (u32)(output_buf[3] & 0xFFFFFFFF));

    return 0;
}
