module top(input logic adc_miso, input logic n_reset,
	output 	logic pwm, output logic adc_clk, output logic adc_mosi, output logic adc_cs, input logic mcu_clk, input logic mcu_cs, input logic mcu_mosi, output logic mcu_miso
);
	logic n_readings_updated;
	logic int_osc;
	logic[7:0] duty;
	logic[11:0] v_diff;
	logic [15:0] setpoint;// = 16'd320;
	logic [15:0] debug_data;
	// logic[8:0] setpoint_offset;
	// assign setpoint =setpoint_offset+16'd170;
	logic conversion_stable;
	// logic[7:0] trunc_v_diff;
	// assign trunc_v_diff = v_diff[11:4];
	logic[15:0] pos;
	// field_to_position f_to_p(v_diff, pos_mm);

`ifdef OSS_CAD
	SB_HFOSC #(.CLKHF_DIV("0b00")) hf_osc (.CLKHFPU(1'b1), .CLKHFEN(1'b1), .CLKHF(int_osc));
`else
	HSOSC hf_osc (.CLKHFPU(1'b1), .CLKHFEN(1'b1), .CLKHF(int_osc));
`endif
	// sweep_8bit sweep(int_osc,1'b1, setpoint_offset );
  // pwm pwm_gen(int_osc, 1'b1, duty, pwm);
	pwm pwm_gen(int_osc, 1'b1, duty, pwm);
	// assign pwm=1;
// 	logic conversion_load;

// always_ff @(posedge int_osc) begin
//     if (!n_reset)
//         conversion_load <= 1'b0;
//     else
//         conversion_load <= !n_readings_updated;
// end

pipelined_conversion conversion (
    .clk(int_osc),
    .n_reset(n_reset && n_readings_updated),
    .v_diff(v_diff),
    .conversion_stable(conversion_stable),
    .position(pos)
);
	adc_spi adc(int_osc, 1'b1, adc_miso, adc_mosi, adc_cs, adc_clk, v_diff, n_readings_updated);
	// pipelined_conversion conversion(int_osc, n_readings_updated, v_diff, conversion_stable,pos );
	logic [15:0] gain_request_id, applied_gain_id;
	logic signed [15:0] requested_kp, requested_ki, requested_kd;
	logic signed [15:0] active_kp, active_ki, active_kd;
	pipelined_pid_controller pid (
	    .clk(int_osc), .n_reset(n_reset), .enable(conversion_stable),
	    .desired_state(setpoint), .current_state(pos), .debug(debug_data), .out(duty),
	    .gain_request_id(gain_request_id), .requested_kp(requested_kp),
	    .requested_ki(requested_ki), .requested_kd(requested_kd),
	    .applied_gain_id(applied_gain_id), .active_kp(active_kp),
	    .active_ki(active_ki), .active_kd(active_kd)
	);
	mcu_interface mcu (
	    .clk(int_osc), .n_reset(n_reset), .sck(mcu_clk), .cs_n(mcu_cs),
	    .position(pos), .duty(duty), .mosi(mcu_mosi), .miso(mcu_miso),
	    .desired_setpoint(setpoint), .gain_request_id(gain_request_id),
	    .requested_kp(requested_kp), .requested_ki(requested_ki), .requested_kd(requested_kd),
	    .applied_gain_id(applied_gain_id), .active_kp(active_kp), .active_ki(active_ki), .active_kd(active_kd)
	);

endmodule
