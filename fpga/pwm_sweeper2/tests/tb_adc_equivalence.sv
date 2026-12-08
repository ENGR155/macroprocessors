`timescale 1ns/1ps
module tb_adc_equivalence;
    reg clk = 0, n_reset = 0, miso = 0;
    always #10 clk = ~clk;
    wire mosi, cs, sck, tick, old_mosi, old_cs, old_sck, old_tick;
    wire [11:0] value, old_value;
    adc_spi dut(clk, n_reset, miso, mosi, cs, sck, value, tick);
    original_adc_spi reference_adc(clk, n_reset, miso, old_mosi, old_cs, old_sck, old_value, old_tick);
    initial begin
        #25; n_reset = 1;
        for (integer n = 0; n < 50000; n = n + 1) begin
            @(negedge clk);
            miso = ((n * 1237) ^ (n >> 3)) & 1;
            #1;
            if ({mosi,cs,sck,value,tick} !== {old_mosi,old_cs,old_sck,old_value,old_tick})
                $fatal(1, "ADC behavior changed at clock %0d", n);
        end
        $display("PASS ADC equivalence: 50000 clock cycles, unchanged SPI/sample timing and values");
        $finish;
    end
endmodule
