module pid_gold(input clk, n_reset, enable, input [15:0] desired_state, current_state,
                output [7:0] out);
    original_pid_controller controller(clk, n_reset, enable, desired_state, current_state, , out);
endmodule
module pid_gate(input clk, n_reset, enable, input [15:0] desired_state, current_state,
                output [7:0] out);
    pipelined_pid_controller controller(
        .clk(clk), .n_reset(n_reset), .enable(enable), .desired_state(desired_state),
        .current_state(current_state), .debug(), .out(out),
        .gain_request_id(16'b0), .requested_kp(16'b0), .requested_ki(16'b0), .requested_kd(16'b0),
        .applied_gain_id(), .active_kp(), .active_ki(), .active_kd());
endmodule
