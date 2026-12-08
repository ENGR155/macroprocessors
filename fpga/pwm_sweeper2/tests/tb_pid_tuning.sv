`timescale 1ns/1ps
module tb_pid_tuning;
    reg clk = 0;
    always #10 clk = ~clk;
    reg n_reset = 1, sck = 0, cs_n = 1, mosi = 0, enable = 1;
    wire miso;
    wire [15:0] target, request_id, applied_id;
    wire signed [15:0] request_kp, request_ki, request_kd, kp, ki, kd;
    wire [7:0] pid_out, original_out;
    wire [15:0] debug_data, original_debug, original_target;
    wire original_miso;
    reg [151:0] received, packet;
    integer assertions = 0;
    mcu_interface dut (
        .clk(clk), .n_reset(n_reset), .sck(sck), .cs_n(cs_n), .position(16'd286),
        .duty(8'h55), .mosi(mosi), .miso(miso), .desired_setpoint(target),
        .gain_request_id(request_id), .requested_kp(request_kp), .requested_ki(request_ki),
        .requested_kd(request_kd), .applied_gain_id(applied_id), .active_kp(kp), .active_ki(ki), .active_kd(kd)
    );
    pipelined_pid_controller controller (
        .clk(clk), .n_reset(n_reset), .enable(enable), .desired_state(16'd286),
        .current_state(16'd302), .debug(debug_data), .out(pid_out),
        .gain_request_id(request_id), .requested_kp(request_kp), .requested_ki(request_ki),
        .requested_kd(request_kd), .applied_gain_id(applied_id), .active_kp(kp), .active_ki(ki), .active_kd(kd)
    );
    // Generated under build/ by run_tests.ps1; originals are never edited.
    original_pid_controller reference_pid(clk, n_reset, enable, 16'd286, 16'd302, original_debug, original_out);
    original_mcu_interface reference_spi(clk, n_reset, sck, cs_n, 16'd286, 8'h55, mosi, original_miso, original_target);

    task check(input condition, input [511:0] message);
        begin
            assertions = assertions + 1;
            if (condition !== 1'b1) $fatal(1, "%0s", message);
        end
    endtask
    function [151:0] pid_packet(input [15:0] opcode, id, p, i, d, goal);
        reg [15:0] checksum;
        begin
            checksum = goal ^ opcode ^ id ^ p ^ i ^ d ^ ~id;
            pid_packet = {8'b0, goal, opcode, id, p, i, d, ~id, checksum, (16'hc35a | (goal & 16'h0001))};
        end
    endfunction
    task transfer(input [151:0] data, input integer bits);
        integer b;
        begin
            cs_n = 0; #200;
            received = 0;
            for (b = bits - 1; b >= 0; b = b - 1) begin
                mosi = data[b]; #200; sck = 1; #100;
                received = {received[150:0], miso};
                #100; sck = 0; #200;
            end
            cs_n = 1; #200;
            check(miso === 1'bz, "MISO releases when CS is high");
        end
    endtask
    task check_reply(input [15:0] expected_id, p, i, d, input pending);
        reg [111:0] payload;
        reg [15:0] checksum;
        begin
            payload = received[151:40];
            checksum = payload[111:96] ^ payload[95:80] ^ payload[79:64] ^
                payload[63:48] ^ payload[47:32] ^ payload[31:16] ^ payload[15:0];
            check(received[151:128] == {8'h55, 16'd286}, "Original telemetry prefix");
            check(received[127:112] == 16'h4d50, "PID readback header");
            check(received[111:96] == expected_id, "Applied request ID readback");
            check(received[95:48] == {p,i,d}, "All three applied gains read back");
            check(received[47:40] == {7'b0,pending}, "Pending flag readback");
            check(received[39:24] == checksum, "Reply checksum");
        end
    endtask
    initial begin
        #1;
        check({kp,ki,kd} == {16'd1800,16'd1000,16'd15000}, "Configuration defaults without reset pulse");
        #99; n_reset = 0; #100; n_reset = 1; #800;
        check({kp,ki,kd} == {16'd1800,16'd1000,16'd15000}, "Working-source default gains preserved");
        check(pid_out === original_out, "Default PID output equals original controller");
        check(controller.counter === reference_pid.counter, "Original PID cycle count preserved");
        transfer({128'b0, 8'b0, 16'd286}, 24);
        transfer({128'b0, 8'b0, 16'd286}, 24);
        check(target == 286 && original_target == 286, "Original 24-bit next-CS target behavior");
        transfer(pid_packet(16'h5047, 1, 2400, 0, 16000, 286), 152);
        check(request_id == 1 && applied_id == 0, "Write stages while calculation enabled");
        check({kp,ki,kd} == {16'd1800,16'd1000,16'd15000}, "No mid-calculation gain change");
        check(original_target == 286, "Extended write preserves legacy FPGA target");
        transfer(pid_packet(16'h5051, 0, 0, 0, 0, 286), 152);
        check_reply(0, 1800, 1000, 15000, 1);
        // A second write cannot overwrite an outstanding complete gain set.
        transfer(pid_packet(16'h5047, 2, 999, 999, 999, 286), 152);
        check(request_id == 1 && request_kp == 2400, "Pending set cannot be overwritten");
        enable = 0; #200;
        check(applied_id == 1 && {kp,ki,kd} == {16'd2400,16'd0,16'd16000}, "Atomic gain commit during idle");
        enable = 1; #800;
        transfer(pid_packet(16'h5051, 0, 0, 0, 0, 287), 152);
        check_reply(1, 2400, 0, 16000, 0);
        transfer(pid_packet(16'h5051, 0, 0, 0, 0, 287), 152);
        check(target == 287 && original_target == 287, "Odd target LSB survives legacy extended frames");
        transfer(pid_packet(16'h5047, 1, 111, 111, 111, 287), 152);
        check(request_id == 1 && request_kp == 2400, "Repeated ID is idempotent");
        packet = pid_packet(16'h5047, 2, 1, 2, 3, 287); packet[20] = ~packet[20];
        transfer(packet, 152); check(request_id == 1, "Bad checksum rejected");
        transfer(pid_packet(16'h5047, 2, 16'h8000, 0, 0, 287), 152);
        check(request_id == 1, "Negative or out-of-range gain rejected");
        transfer(pid_packet(16'h5047, 2, 1, 2, 3, 287), 151);
        check(request_id == 1, "Truncated PID frame rejected");
        // Clock one extra bit in the same CS interval.
        packet = pid_packet(16'h5047, 2, 1, 2, 3, 287);
        cs_n = 0; #200;
        for (integer b = 151; b >= 0; b = b - 1) begin
            mosi = packet[b]; #200; sck = 1; #200; sck = 0; #200;
        end
        mosi = 1; #200; sck = 1; #200; sck = 0; #200; cs_n = 1; #200;
        check(request_id == 1, "Oversized PID frame rejected");
        transfer(pid_packet(16'h5047, 2, 0, 32767, 32767, 287), 152);
        check(request_id == 2, "Both gain bounds accepted");
        enable = 0; #200;
        check(applied_id == 2 && {kp,ki,kd} == {16'd0,16'd32767,16'd32767}, "Boundary gains commit");
        n_reset = 0; #100; n_reset = 1; #100;
        check(applied_id == 0 && {kp,ki,kd} == {16'd1800,16'd1000,16'd15000}, "Reset restores working defaults");
        $display("PASS FPGA PID tuning: %0d assertions", assertions);
        $finish;
    end
    initial begin #20000000; $fatal(1, "test timeout"); end
endmodule
