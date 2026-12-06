`timescale 1ns/1ps
module tb_gap_link;
    localparam integer FRAME_BITS = 112;
    localparam integer SPI_HALF_PERIOD = 4000; // 125 kHz SPI
    localparam integer RAMP_CYCLES = 8; // Shorten the ramp interval for simulation.

    logic clk = 0, n_reset = 0, sck = 0, cs_n = 1, mosi = 0;
    logic position_valid = 0;
    logic [15:0] sweep_target = 282, position = 281;
    logic [7:0] duty = 128;
    wire [15:0] setpoint;
    wire miso;
    logic [FRAME_BITS-1:0] reply;
    logic passed = 0;

    always #10 clk = !clk;

    gap_link #(.RAMP_CYCLES(RAMP_CYCLES)) dut (
        .clk(clk), .n_reset(n_reset), .spi_clk(sck), .spi_cs_n(cs_n),
        .mosi(mosi), .miso(miso), .sweep_target(sweep_target),
        .position(position), .position_valid(position_valid), .duty(duty),
        .setpoint(setpoint)
    );

    function automatic [FRAME_BITS-1:0] set_command(input logic [15:0] id, target);
        set_command = {16'ha501, id, target, ~target, ~id, 16'h5afe, 16'hc35a};
    endfunction

    task automatic start_frame;
        cs_n = 0;
        #(SPI_HALF_PERIOD);
    endtask

    task automatic clock_frame(input logic [FRAME_BITS-1:0] request, input integer length);
        reply = '0;
        for (integer bit_number = 0; bit_number < length; bit_number++) begin
            mosi = bit_number < FRAME_BITS ? request[FRAME_BITS-1-bit_number] : 1'b0;
            #(SPI_HALF_PERIOD);
            sck = 1;
            reply = {reply[FRAME_BITS-2:0], miso};
            #(SPI_HALF_PERIOD);
            sck = 0;
        end
        #(SPI_HALF_PERIOD);
    endtask

    task automatic end_frame;
        cs_n = 1;
        #1;
        if (miso !== 1'bz) $fatal(1, "MISO must be released with CS high");
        #(SPI_HALF_PERIOD);
    endtask

    task automatic transfer(input logic [FRAME_BITS-1:0] request, input integer length);
        start_frame();
        clock_frame(request, length);
        end_frame();
    endtask

    task automatic expect_setpoint(input logic [15:0] expected);
        if (setpoint !== expected)
            $fatal(1, "Setpoint = %0d, expected %0d at %0t", setpoint, expected, $time);
    endtask

    task automatic expect_reply(
        input logic [15:0] measured, active, goal, status, accepted_id
    );
        logic [15:0] checksum;
        checksum = 16'h4d31 ^ measured ^ active ^ goal ^ status ^ accepted_id;
        if (reply !== {16'h4d31, measured, active, goal, status, accepted_id, checksum})
            $fatal(1, "SPI reply = %h, expected %h", reply,
                   {16'h4d31, measured, active, goal, status, accepted_id, checksum});
    endtask

    task automatic expect_ramp(input integer first, goal, step);
        @(negedge clk);
        position_valid = 0;
        for (integer expected = first; expected != goal; expected += step) begin
            @(negedge clk);
            expect_setpoint(16'(expected + step));
            repeat (RAMP_CYCLES - 1) begin
                @(negedge clk);
                expect_setpoint(16'(expected + step));
            end
        end
        repeat (RAMP_CYCLES) @(negedge clk);
        expect_setpoint(16'(goal));
    endtask

    initial begin
        repeat (4) @(negedge clk);
        n_reset = 1;
        if (miso !== 1'bz) $fatal(1, "MISO must start in high impedance");
        transfer(set_command(1, 300), FRAME_BITS);
        transfer('0, FRAME_BITS);
        expect_reply(0, 282, 282, 16'h0080, 0);

        // Hold the snapshot even if the FPGA publishes new values during the frame.
        start_frame();
        @(negedge clk);
        position_valid = 1;
        duty = 129;
        sweep_target = 283;
        clock_frame('0, FRAME_BITS);
        end_frame();
        expect_reply(0, 282, 282, 16'h0080, 0);
        expect_setpoint(283);

        @(negedge clk);
        position_valid = 0;
        position = 999; // Intermediate divider output must stay off the link.
        transfer(set_command(0, 300), FRAME_BITS);
        transfer(set_command(1, 239), FRAME_BITS);
        transfer(set_command(1, 326), FRAME_BITS);
        transfer(set_command(1, 300), FRAME_BITS - 1);
        transfer(set_command(1, 300), FRAME_BITS + 1);
        transfer(set_command(1, 300) ^ (112'd1 << 48), FRAME_BITS);
        transfer(set_command(1, 300) ^ (112'd1 << 32), FRAME_BITS);
        transfer(set_command(1, 300) ^ (112'd1 << 16), FRAME_BITS);
        transfer(set_command(1, 300) ^ 112'd1, FRAME_BITS);
        transfer('0, FRAME_BITS);
        expect_reply(281, 283, 283, 16'h0181, 0);

        // Accept the upper endpoint after CS rises, beginning at the live sweep target.
        @(negedge clk);
        position = 284;
        position_valid = 1;
        repeat (2) @(negedge clk);
        start_frame();
        clock_frame(set_command(1, 325), FRAME_BITS);
        expect_reply(284, 283, 283, 16'h0181, 0);
        if (dut.accepted_id !== 16'd0) $fatal(1, "Command committed with CS still low");
        end_frame();
        expect_setpoint(283);
        transfer('0, FRAME_BITS);
        expect_reply(284, 283, 325, 16'h0381, 1);
        expect_ramp(283, 325, 1);

        @(negedge clk);
        sweep_target = 277;
        transfer(set_command(1, 270), FRAME_BITS); // Replay the last accepted ID.
        transfer('0, FRAME_BITS);
        expect_reply(284, 325, 325, 16'h0381, 1);
        expect_setpoint(325);

        // Retarget at the lower endpoint, checking the conversion gating in both directions.
        @(negedge clk);
        position = 301;
        position_valid = 1;
        repeat (2) @(negedge clk);
        transfer(set_command(2, 240), FRAME_BITS);
        transfer('0, FRAME_BITS);
        expect_reply(301, 325, 240, 16'h0381, 2);
        expect_ramp(325, 240, -1);
        transfer('0, FRAME_BITS);
        expect_reply(301, 240, 240, 16'h0381, 2);

        @(negedge clk);
        n_reset = 0;
        repeat (4) @(negedge clk);
        n_reset = 1;
        expect_setpoint(277);
        transfer('0, FRAME_BITS);
        expect_reply(0, 277, 277, 16'h0081, 0);

        passed = 1;
        $display("PASS tb_gap_link");
        $finish;
    end

    initial begin
        #50_000_000;
        $fatal(1, "SPI bench timed out");
    end
endmodule
