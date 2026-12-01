`timescale 1ns/1ps
module tb_pipelined_conversion;
    localparam integer DIVIDE_CYCLES = 19;
    localparam integer ADC_CODES = 4096;

    logic clk = 0, n_reset = 0;
    logic [11:0] v_diff = 0;
    wire conversion_stable;
    wire [15:0] position;
    logic passed = 0;

    always #10 clk = !clk;

    pipelined_conversion dut (
        .clk(clk), .n_reset(n_reset), .v_diff(v_diff),
        .conversion_stable(conversion_stable), .position(position)
    );

    task automatic load_input(input logic [11:0] code);
        // Drive on falling edges so the divider samples a stable input.
        @(negedge clk);
        v_diff = code;
        n_reset = 0;
        @(negedge clk);
        if (conversion_stable !== 1'b0 || position !== 16'd0)
            $fatal(1, "Divider reset did not clear the output for input %0d", code);
        n_reset = 1;
    endtask

    task automatic expect_position(input logic [11:0] sampled_code);
        integer expected;
        expected = 511630 / (433 + int'(sampled_code));
        for (integer cycle = 1; cycle <= DIVIDE_CYCLES; cycle++) begin
            @(negedge clk);
            if (conversion_stable !== 1'b0)
                $fatal(1, "Early position valid for input %0d at cycle %0d", sampled_code, cycle);
        end
        repeat (3) begin
            @(negedge clk);
            if (conversion_stable !== 1'b1 || position !== expected[15:0])
                $fatal(1, "Input %0d: valid=%b, position=%0d, expected valid=1, position=%0d",
                       sampled_code, conversion_stable, position, expected);
        end
    endtask

    initial begin
        // Interrupt a conversion, then change the live input after latching the new code.
        load_input(12'd800);
        repeat (5) @(negedge clk);
        load_input(12'd1355);
        v_diff = 12'd4095;
        expect_position(12'd1355);

        // Use ordinary integer division as the reference for all 12-bit ADC codes.
        for (integer code = 0; code < ADC_CODES; code++) begin
            load_input(code[11:0]);
            expect_position(code[11:0]);
        end

        passed = 1;
        $display("PASS tb_pipelined_conversion (%0d ADC codes and restart)", ADC_CODES);
        $finish;
    end

    initial begin
        #5_000_000;
        $fatal(1, "Position converter bench timed out");
    end
endmodule
