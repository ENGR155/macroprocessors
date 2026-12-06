module top(input logic adc_miso, input logic n_reset,
	output 	logic pwm, output logic adc_clk, output logic adc_mosi, output logic adc_cs,
	input logic mcu_clk, input logic mcu_cs, input logic mcu_mosi, output wire mcu_miso
);
	localparam [15:0] SWEEP_MIN = 16'd240, SWEEP_MAX = 16'd325;
	logic n_readings_updated;
	logic int_osc;
	logic[7:0] duty;
	logic[11:0] v_diff;
	logic [15:0] setpoint;
	logic [15:0] debug_data;
	logic [7:0] sweep_offset, registered_sweep_offset;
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
	sweep_8bit #(.MAX_COUNT(SWEEP_MAX - SWEEP_MIN)) sweep(int_osc, 1'b1, sweep_offset);
	// Split the sweep subtraction from the base addition that feeds the PID and SPI.
	always_ff @(posedge int_osc) begin
	    registered_sweep_offset <= sweep_offset;
	end
  // pwm pwm_gen(int_osc, 1'b1, duty, pwm);
	pwm pwm_gen(int_osc, 1'b1, duty, pwm);
	// assign pwm=1;
pipelined_conversion conversion (
    .clk(int_osc),
    // The ADC registers v_diff and its active-low update pulse together.
    .n_reset(n_reset && n_readings_updated),
    .v_diff(v_diff),
    .conversion_stable(conversion_stable),
    .position(pos)
);
	adc_spi adc(int_osc, 1'b1, adc_miso, adc_mosi, adc_cs, adc_clk, v_diff, n_readings_updated);
	// pipelined_conversion conversion(int_osc, n_readings_updated, v_diff, conversion_stable,pos );
	pipelined_pid_controller pid(int_osc, n_reset, conversion_stable,setpoint, pos, debug_data, duty);
	gap_link #(.MIN_TARGET(SWEEP_MIN), .MAX_TARGET(SWEEP_MAX)) gap_interface (
	    .clk(int_osc), .n_reset(n_reset), .spi_clk(mcu_clk), .spi_cs_n(mcu_cs),
	    .mosi(mcu_mosi), .miso(mcu_miso), .sweep_target(SWEEP_MIN + {8'b0, registered_sweep_offset}),
	    .position(pos), .position_valid(conversion_stable), .duty(duty), .setpoint(setpoint)
	);

endmodule
