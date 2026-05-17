`timescale 1ns / 1ps

module cnn_top (
    input clk,
    input rst_n,
    input start,
    
    // Giao ti?p ?? Controller n?p ?nh vï¿½o (Write Port)
    input [9:0] ext_img_addr,
    input signed [7:0] ext_img_data,
    input ext_img_we,
    
    output reg done,
    output wire [5:0] best_class
);

/*
   wire clock100mhz;
   wire locked;
    
    pll pll_inst
 (
  // Clock out ports
  .clk_out1(clock100mhz),
  // Status and control signals
  .reset(~rst_n),
  .locked(locked),
 // Clock in ports
  .clk_in1_p(sys_clk_p),
  .clk_in1_n(sys_clk_n)
 );*/
    // ==========================================
    // 1. KHAI Bï¿½O Cï¿½C KH?I B? NH? (BLOCK RAMs)
    // ==========================================
    (* ramstyle = "block" *)reg signed [7:0]  img_ram  [0:783];   // Ch?a ?nh ??u vï¿½o (28x28)
    (* ramstyle = "block" *)reg signed [7:0]  conv_ram [0:5407];  // K?t qu? sau Conv + ReLU (8x26x26)
    (* romstyle = "block" *)reg signed [7:0]  pool_ram [0:1351];  // K?t qu? sau MaxPool (8x13x13)
    (* romstyle = "block" *)reg signed [31:0] fc_ram   [0:35];    // K?t qu? sau FC (36 classes)

    // ==========================================
    // 2. KHAI Bï¿½O Dï¿½Y K?T N?I (WIRES) CHO Cï¿½C LAYER
    // ==========================================
    // Tï¿½n hi?u ?i?u khi?n
    reg start_conv, start_pool, start_fc, start_argmax;
    wire done_conv, done_pool, done_fc, done_argmax;

    // Giao ti?p RAM c?a Conv Layer
    wire [9:0]  conv_img_addr;
    wire [12:0] conv_out_addr;
    wire signed [7:0] conv_out_data; // ?ï¿½ s?a thï¿½nh 8-bit vï¿½ Conv Layer tï¿½ch h?p s?n ReLU
    wire conv_out_we;

    // Giao ti?p RAM c?a MaxPool Layer (??c tr?c ti?p t? conv_ram)
    wire [12:0] pool_in_addr;
    wire [10:0] pool_out_addr;
    wire signed [7:0] pool_out_data;
    wire pool_out_we;

    // Giao ti?p RAM c?a FC Layer
    wire [10:0] fc_in_addr;
    wire [5:0]  fc_out_addr;
    wire signed [31:0] fc_out_data;
    wire fc_out_we;

    // Giao ti?p RAM c?a Argmax Layer
    wire [5:0] argmax_in_addr;

    
    // IMG RAM
    always @(posedge clk) begin
        if (ext_img_we) img_ram[ext_img_addr] <= ext_img_data;
    end
    // Ä?á»?c Ä'á»"ng bá»™ (Táº¡o 1 clock delay)
    reg signed [7:0] img_read_data;
    always @(posedge clk) img_read_data <= img_ram[conv_img_addr];
    
    // CONV RAM
    always @(posedge clk) begin
        if (conv_out_we) conv_ram[conv_out_addr] <= conv_out_data;
    end
    reg signed [7:0] conv_read_data;
    always @(posedge clk) conv_read_data <= conv_ram[pool_in_addr]; 

    // POOL RAM 
    always @(posedge clk) begin
        if (pool_out_we) pool_ram[pool_out_addr] <= pool_out_data;
    end
    reg signed [7:0] pool_read_data;
    always @(posedge clk) pool_read_data <= pool_ram[fc_in_addr];

    // FC RAM 
    always @(posedge clk) begin
        if (fc_out_we) fc_ram[fc_out_addr] <= fc_out_data;
    end
    reg signed [31:0] fc_read_data;
    always @(posedge clk) fc_read_data <= fc_ram[argmax_in_addr];

    // ==========================================
    // 4. KH?I T?O Cï¿½C MODULE CON (INSTANTIATION)
    // ==========================================
    conv_layer u_conv (
        .clk(clk), .rst_n(rst_n), .start(start_conv), .done(done_conv),
        .img_addr(conv_img_addr), .img_data(img_read_data),
        .conv_addr(conv_out_addr), .conv_data(conv_out_data), .conv_we(conv_out_we)
    );

    maxpool_layer u_pool (
        .clk(clk), .rst_n(rst_n), .start(start_pool), .done(done_pool),
        .relu_addr(pool_in_addr), .relu_data(conv_read_data), // pool lay truc tiep ket qua tu conv
        .pool_addr(pool_out_addr), .pool_data(pool_out_data), .pool_we(pool_out_we)
    );

    fc_layer u_fc (
        .clk(clk), .rst_n(rst_n), .start(start_fc), .done(done_fc),
        .pool_addr(fc_in_addr), .pool_data(pool_read_data),
        .fc_addr(fc_out_addr), .fc_data(fc_out_data), .fc_we(fc_out_we)
    );

    argmax_layer u_argmax (
        .clk(clk), .rst_n(rst_n), .start(start_argmax), .done(done_argmax),
        .fc_addr(argmax_in_addr), .fc_data(fc_read_data),
        .best_class(best_class)
    );

    // ==========================================
    // 5. STATE MACHINE ?I?U KHI?N PIPELINE
    // ==========================================
    parameter IDLE    = 3'd0,
              RUN_CONV= 3'd1,
              RUN_POOL= 3'd2,
              RUN_FC  = 3'd3,
              RUN_AMAX= 3'd4,
              DONE    = 3'd5;

    reg [2:0] state;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            state <= IDLE; done <= 0;
            start_conv <= 0; start_pool <= 0; start_fc <= 0; start_argmax <= 0;
        end else begin
            case (state)
                IDLE: begin
                    done <= 0;
                    if (start) begin 
                        start_conv <= 1; 
                        state <= RUN_CONV; 
                    end
                end
                
                RUN_CONV: begin
                    start_conv <= 0;
                    if (done_conv) begin 
                        start_pool <= 1; // B? qua RUN_RELU, ?i th?ng vï¿½o RUN_POOL
                        state <= RUN_POOL; 
                    end
                end
                
                RUN_POOL: begin
                    start_pool <= 0;
                    if (done_pool) begin 
                        start_fc <= 1; 
                        state <= RUN_FC; 
                    end
                end
                
                RUN_FC: begin
                    start_fc <= 0;
                    if (done_fc) begin 
                        start_argmax <= 1; 
                        state <= RUN_AMAX; 
                    end
                end
                
                RUN_AMAX: begin
                    start_argmax <= 0;
                    if (done_argmax) state <= DONE;
                end
                
                DONE: begin
                    done <= 1;
                    if (!start) state <= IDLE; // Ch? controller h? tï¿½n hi?u start m?i quay v? IDLE
                end
                
                default: state <= IDLE;
            endcase
        end
    end
endmodule