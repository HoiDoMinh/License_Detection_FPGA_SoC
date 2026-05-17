set_property CFGBVS VCCO [current_design]
set_property CONFIG_VOLTAGE 3.3 [current_design]

# Ràng bu?c th?i gian (Timing Constraint) cho Clock 155.52 MHz (Chu k? ~ 6.430 ns)
create_clock -period 6.430 -name sys_clk_pin -waveform {0.000 3.215} [get_ports diff_clock_rtl_0_clk_p]
############## clock define ##################
set_property PACKAGE_PIN R4 [get_ports diff_clock_rtl_0_clk_p]
set_property IOSTANDARD DIFF_SSTL15 [get_ports diff_clock_rtl_0_clk_p]

set_property PACKAGE_PIN T4 [get_ports diff_clock_rtl_0_clk_n]
set_property IOSTANDARD DIFF_SSTL15 [get_ports diff_clock_rtl_0_clk_n]
############## reset define ##################
set_property PACKAGE_PIN T6 [get_ports reset_rtl_0]
set_property IOSTANDARD LVCMOS15 [get_ports reset_rtl_0]
# UART RX
set_property PACKAGE_PIN Y12 [get_ports uart_rtl_0_rxd]
set_property IOSTANDARD LVCMOS33 [get_ports uart_rtl_0_rxd]

# UART TX
set_property PACKAGE_PIN Y11 [get_ports uart_rtl_0_txd]
set_property IOSTANDARD LVCMOS33 [get_ports uart_rtl_0_txd]