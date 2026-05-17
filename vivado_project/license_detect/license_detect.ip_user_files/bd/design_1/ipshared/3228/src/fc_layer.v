`timescale 1ns / 1ps

module fc_layer (
    input clk, rst_n, start,
    output reg done,
    
    output reg [10:0] pool_addr,
    input signed [7:0] pool_data,
    
    output reg [5:0] fc_addr,
    output reg signed [31:0] fc_data,
    output reg fc_we
);

    
	 (* ramstyle = "block" *) reg signed [7:0] w_mem [0:48671]; 
    (* romstyle = "block" *) reg signed [15:0] b_mem [0:35];
    
    initial begin
        $readmemh("fc_weight.mem", w_mem);
        $readmemh("fc_bias.mem", b_mem);
    end

    // 2. THANH GHI �?ỆM �?Ể �?ỌC ROM (Bắt buộc phải có để FPGA không dùng cổng logic)
    reg [15:0] w_addr;
    reg signed [7:0] w_data_reg;
    
    reg [5:0] b_addr;
    reg signed [15:0] b_data_reg;

    always @(posedge clk) begin
        w_data_reg <= w_mem[w_addr];
        b_data_reg <= b_mem[b_addr];
    end

    reg [2:0] state;
    integer out_idx, in_idx;
    reg signed [31:0] acc;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            state <= 0; done <= 0; fc_we <= 0;
            out_idx <= 0; in_idx <= 0; w_addr <= 0; b_addr <= 0;
        end else begin
            case (state)
                0: begin
                    done <= 0; fc_we <= 0;
                    if (start) begin 
                        out_idx <= 0; 
                        in_idx <= 0; 
                        acc <= 0; 
                        w_addr <= 0; // Khởi động địa chỉ quét từ 0
                        b_addr <= 0;
                        state <= 1; 
                    end
                end
                
                // STATE 1: CẤP �?ỊA CHỈ CHO ROM VÀ RAM
                1: begin
                    pool_addr <= in_idx;
                    state <= 2;
                end
                
                // STATE 2: TRẠNG TH�?I WAIT - �?ỢI 1 CLOCK �?Ể ROM NHẢ DỮ LIỆU VÀO THANH GHI
                2: begin 
                    state <= 3;
                end
                
                // STATE 3: THỰC HIỆN T�?NH TO�?N VÀ TĂNG BIẾN �?ẾM
                3: begin 
                    acc <= acc + ($signed(pool_data) * $signed(w_data_reg));
                    
                    w_addr <= w_addr + 1; // Tịnh tiến địa chỉ tr�?ng số, KHÔNG DÙNG PHÉP NHÂN
                    
                    if (in_idx == 1351) begin
                        in_idx <= 0;
                        b_addr <= out_idx; // Chuẩn bị đ�?c Bias
                        state <= 4; 
                    end else begin
                        in_idx <= in_idx + 1;
                        state <= 1;
                    end
                end
                
                // STATE 4: �?ỢI 1 CLOCK �?Ể �?ỌC BIAS
                4: begin
                    state <= 5;
                end
                
                // STATE 5: CỘNG BIAS, GHI KẾT QUẢ VÀO RAM
                5: begin 
                    fc_data <= acc + $signed(b_data_reg);
                    fc_addr <= out_idx[5:0];
                    fc_we <= 1;
                    state <= 6;
                end
                
                // STATE 6: CHUYỂN SANG CLASS TIẾP THEO
                6: begin
                    fc_we <= 0; acc <= 0;
                    if (out_idx == 35) begin
                        state <= 7;
                    end else begin 
                        out_idx <= out_idx + 1;
                        b_addr <= out_idx + 1; // Load địa chỉ bias tiếp theo
                        state <= 1; 
                    end
                end
                
                7: begin done <= 1; if (!start) state <= 0; end
            endcase
        end
    end
endmodule