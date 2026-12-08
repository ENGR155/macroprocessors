// Observe just the actual controller's gain registers; unused DSP arithmetic is
// removed by Yosys, leaving the production handshake/commit logic under test.
module pid_gain_control (
    input logic clk, n_reset, enable,
    input logic [15:0] gain_request_id,
    input logic signed [15:0] requested_kp, requested_ki, requested_kd,
    output wire [15:0] applied_gain_id,
    output wire signed [15:0] active_kp, active_ki, active_kd
);
    pipelined_pid_controller controller (
        .clk(clk), .n_reset(n_reset), .enable(enable),
        .desired_state(16'b0), .current_state(16'b0), .debug(), .out(),
        .gain_request_id(gain_request_id), .requested_kp(requested_kp),
        .requested_ki(requested_ki), .requested_kd(requested_kd),
        .applied_gain_id(applied_gain_id), .active_kp(active_kp), .active_ki(active_ki), .active_kd(active_kd)
    );
endmodule
