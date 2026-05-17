`timescale 1ns / 1ps

module maxpool_layer (
    input clk, rst_n, start,
    output reg done,
    
    output reg [12:0] relu_addr,
    input signed [7:0] relu_data,
    
    output reg [10:0] pool_addr,     // 0 - 1351 (8*13*13)
    output reg signed [7:0] pool_data,
    output reg pool_we
);

    reg [3:0] state; // ĐÃ SỬA TỪ [2:0] THÀNH [3:0] VÌ CÓ TỚI STATE 8
    reg [2:0] oc;         // 0–7
	 reg [3:0] r, c;       // 0–12
    reg signed [7:0] max_val;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            state <= 0; done <= 0; pool_we <= 0;
            oc <= 0; r <= 0; c <= 0;
        end else begin
            case (state)
                0: begin
                    done <= 0; pool_we <= 0;
                    if (start) begin
                        oc <= 0; r <= 0; c <= 0;
                        state <= 1;
                    end
                end
                
                // STATE 1: Yêu cầu lấy addr0
                1: begin 
                    relu_addr <= oc * 676 + (2*r)*26 + (2*c); 
                    state <= 2; 
                end
                
                // STATE 2: Yêu cầu lấy addr1 (Data0 đang bị trễ 1 clock, chưa có ở đây)
                2: begin 
                    relu_addr <= oc * 676 + (2*r)*26 + (2*c+1); 
                    state <= 3; 
                end
                
                // STATE 3: Data0 đã về! Lưu vào max_val. Yêu cầu lấy addr2
                3: begin 
                    max_val <= relu_data; // Đây chính là Data0
                    relu_addr <= oc * 676 + (2*r+1)*26 + (2*c); 
                    state <= 4; 
                end
                
                // STATE 4: Data1 đã về! So sánh. Yêu cầu lấy addr3
                4: begin 
                    if (relu_data > max_val) max_val <= relu_data; 
                    relu_addr <= oc * 676 + (2*r+1)*26 + (2*c+1); 
                    state <= 5; 
                end
                
                // STATE 5: Data2 đã về! So sánh.
                5: begin 
                    if (relu_data > max_val) max_val <= relu_data; 
                    state <= 6; 
                end
                
                // STATE 6: Data3 đã về! Lọc Max lần cuối và ghi kết quả ra RAM
                6: begin
                    pool_data <= (relu_data > max_val) ? relu_data : max_val;
                    pool_addr <= oc * 169 + r * 13 + c;
                    pool_we <= 1;
                    state <= 7;
                end
                
                // STATE 7: Quét các pixel tiếp theo
                7: begin
                    pool_we <= 0;
                    if (c == 12) begin
                        c <= 0;
                        if (r == 12) begin
                            r <= 0;
                            if (oc == 7) state <= 8; // Chuyển tới State DONE
                            else begin oc <= oc + 1; state <= 1; end
                        end else begin r <= r + 1; state <= 1; end
                    end else begin c <= c + 1; state <= 1; end
                end
                
                // STATE 8: Hoàn thành
                8: begin 
                    done <= 1; 
                    if (!start) state <= 0; 
                end
                
                default: state <= 0;
            endcase
        end
    end
endmodule