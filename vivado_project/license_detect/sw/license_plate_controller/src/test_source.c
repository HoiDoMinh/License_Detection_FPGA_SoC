/***********************************************************************

 * Memory map (C_S_AXI_ADDR_WIDTH = 12, base_addr ví dụ 0x43C00000):
 *   Offset 0x000 (reg0)  : [0] = start bit (write 1 để chạy CNN)
 *   Offset 0x004 (reg1)  : [0] = done  (read)
 *   Offset 0x008 (reg2)  : [5:0] = best_class (read)
 *   Offset 0x100–0x13C  : word 64–847 → img_ram[0..783]
 *                          (địa chỉ byte = (64 + pixel_idx) * 4)
 ***********************************************************************/

#include "xparameters.h"
#include "xil_io.h"
#include "xil_printf.h"
#include "sleep.h"

#include "plate_image_data.h"   // sinh từ Python: plate_images[NUM_CHARS][784]

#define CNN_BASE    XPAR_CNN_AXI_CORE_0_S00_AXI_BASEADDR

// ── Offset thanh ghi điều khiển
#define REG_CTRL    0x000   // bit[0] = start
#define REG_DONE    0x004   // bit[0] = done
#define REG_CLASS   0x008   // bit[5:0] = best_class

// ── Vùng nạp ảnh: word 64 → byte offset = 64*4 = 0x100
#define IMG_BASE_OFFSET  (64 * 4)   // = 0x100

// ── Bảng ánh xạ class index → ký tự (phải khớp với training)
static const char CLASS_TABLE[36] = {
    '0','1','2','3','4','5','6','7','8','9',
    'A','B','C','D','E','F','G','H','I','J',
    'K','L','M','N','O','P','Q','R','S','T',
    'U','V','W','X','Y','Z'
};

/*------------------------------------------------------------------
 * Ghi 1 ảnh 28×28 (784 byte) vào img_ram của CNN qua AXI Lite.
 * Mỗi pixel được ghi thành 1 word 32-bit (byte thấp nhất).
 *------------------------------------------------------------------*/
static void cnn_load_image(const unsigned char pixels[784])
{
    for (int i = 0; i < 784; i++) {
        u32 addr = CNN_BASE + IMG_BASE_OFFSET + (u32)(i * 4);
        // pixels[i] đã là Q7, cast sang int8 rồi sign-extend lên 32-bit
        s32 val  = (s32)(s8)pixels[i];
        Xil_Out32(addr, (u32)val);
    }
}

/*------------------------------------------------------------------
 * Kích hoạt CNN và chờ done (polling).
 * Timeout ~1 triệu vòng để tránh treo vô hạn khi lỗi.
 *------------------------------------------------------------------*/
static int cnn_run_and_wait(void)
{
    // 1. Đảm bảo start = 0 trước
    Xil_Out32(CNN_BASE + REG_CTRL, 0x00000000);
    usleep(1);

    // 2. Pulse start = 1
    Xil_Out32(CNN_BASE + REG_CTRL, 0x00000001);

    // 3. Poll done
    u32 timeout = 2000000;
    while (timeout--) {
        u32 done = Xil_In32(CNN_BASE + REG_DONE) & 0x1;
        if (done) {
            // 4. Hạ start để CNN về IDLE
            Xil_Out32(CNN_BASE + REG_CTRL, 0x00000000);
            return 0;  // thành công
        }
    }
    xil_printf("[ERROR] CNN timeout!\r\n");
    Xil_Out32(CNN_BASE + REG_CTRL, 0x00000000);
    return -1; // timeout
}

/*------------------------------------------------------------------
 * Đọc kết quả best_class
 *------------------------------------------------------------------*/
static u32 cnn_read_class(void)
{
    return Xil_In32(CNN_BASE + REG_CLASS) & 0x3F;  // 6-bit
}

int main(void)
{
    xil_printf("\r\n=== PLATE RECOGNITION ===\r\n");
    xil_printf("So ky tu phat hien: %d\r\n\r\n", NUM_CHARS);

    char plate_result[NUM_CHARS + 1];
    plate_result[NUM_CHARS] = '\0';

    for (int i = 0; i < NUM_CHARS; i++) {
        xil_printf("--- Xu ly ky tu [%d/%d] ---\r\n", i + 1, NUM_CHARS);

        // 1. Nạp ảnh ký tự thứ i vào img_ram
        cnn_load_image(plate_images[i]);

        // 2. Chạy CNN và chờ kết quả
        int ret = cnn_run_and_wait();
        if (ret != 0) {
            plate_result[i] = '?';
            continue;
        }

        // 3. Đọc và decode class
        u32 cls = cnn_read_class();
        char temp_char;

        if (cls < 36) {
            temp_char = CLASS_TABLE[cls];
        } else {
            temp_char = '?';
        }

        // =========================================================
        // 4. HẬU XỬ LÝ (POST-PROCESSING) CHỐNG NHẬN DIỆN NHẦM
        // =========================================================
        if (temp_char != '?') {
            if (i == 2) {
                // Ký tự thứ 3 (Index 2) thường là Chữ cái (VD: 29T, 29B...)
                if (temp_char == '8') temp_char = 'B';
                else if (temp_char == '0') temp_char = 'D'; // Hoặc 'O' tùy luật
                else if (temp_char == '1') temp_char = 'Y';
            }
            else if (i >= 4) {
                // Ký tự từ index 4 trở đi (Phần đuôi) chắc chắn là Số
                if (temp_char == 'B') temp_char = '8';
                else if (temp_char == 'D' || temp_char == 'O') temp_char = '0';
                else if (temp_char == 'I') temp_char = '1';
                else if (temp_char == 'Z') temp_char = '2';
                else if (temp_char == 'S') temp_char = '5';
            }
        }

        // Lưu ký tự đã qua chỉnh sửa vào mảng kết quả
        plate_result[i] = temp_char;
        // =========================================================

        xil_printf("  -> class = %lu  ky tu = '%c'\r\n", cls, plate_result[i]);
    }

    xil_printf("\r\n============================================\r\n");
    xil_printf("BIEN SO NHAN DIEN: %s\r\n", plate_result);
    xil_printf("============================================\r\n");

    return 0;
}
