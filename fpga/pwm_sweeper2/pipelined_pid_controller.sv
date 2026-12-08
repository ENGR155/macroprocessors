module pipelined_pid_controller #(
    parameter logic signed [15:0] KP = 1800, //1800
    parameter logic signed [15:0] KI = 1000, //400, 1000
    parameter logic signed [15:0] KD = 15000 //13000, 14502
    ) (
    input  logic        clk,
    input  logic        n_reset,
    input  logic enable,
    input  logic [15:0] desired_state,
    input  logic [15:0] current_state,
    output logic [15:0] debug,
    output logic [7:0]  out,
    input logic [15:0] gain_request_id,
    input logic signed [15:0] requested_kp, requested_ki, requested_kd,
    output logic [15:0] applied_gain_id = 16'd0,
    output logic signed [15:0] active_kp = KP,
    output logic signed [15:0] active_ki = KI,
    output logic signed [15:0] active_kd = KD
    // output wire  [15:0] debug_out
);
    // FPGA configuration does not necessarily pulse the external reset pin.
    // Initialize the live coefficients in the bitstream as well as on reset.
    logic gain_waiting = 1'b0;
    always_ff @(posedge clk) begin
        if (!n_reset) gain_waiting <= 0;
        else gain_waiting <= gain_request_id != applied_gain_id;
    end
    // Change the entire gain set only while the original PID pipeline is idle.
    // Keep the integral accumulator and original calculation schedule intact.
    always_ff @(posedge clk) begin
        if (!n_reset) begin
            active_kp <= KP; active_ki <= KI; active_kd <= KD;
            applied_gain_id <= 0;
        end else if (!enable && gain_waiting) begin
            active_kp <= requested_kp;
            active_ki <= requested_ki;
            active_kd <= requested_kd;
            applied_gain_id <= gain_request_id;
        end
    end
    // Clamp signed 17-bit arithmetic to a signed 16-bit DSP operand.
    logic [3:0] counter;
    logic signed [15:0] error, next_error;
    dsp_addsub #(1'b1) err_sub (current_state, desired_state, next_error);
    logic signed [15:0] last_state0, last_state1, last_state2, last_state3;

    logic signed [15:0] delta, next_delta;
    // dsp_addsub #(1'b1) del_sub (current_state, last_state2, next_delta);
    dsp_addsub #(1'b1) del_sub (error, last_state2, next_delta);
    // logic signed [31:0] p_scaled, next_p_scaled,  next_d_scaled, d_scaled,  next_accumulation,accumulation, next_PI, PI, PID, next_PID;
    logic signed [31:0] p_scaled,  d_scaled,  accumulation, next_PI, PI, PID, next_PID;

    dsp_mac#(1'b0, 1'b1, 1'b1) p_scaler(clk, n_reset, 1'b1,active_kp, error, p_scaled);
    // dsp_mac i_scaler(1'b1, 1'b1, 1'b1,KI, error, next_i_scaled);
    dsp_mac #(1'b0, 1'b1, 1'b1) d_scaler(clk, n_reset, 1'b1,active_kd, delta, d_scaled);

    dsp_mac #(1'b1, 1'b1, 1'b1)accumulator (clk, n_reset, enable&&(counter==10),error, active_ki, accumulation);
    dsp_addsub PI_add (p_scaled,   $signed(accumulation[31:10]), next_PI);
    dsp_addsub PID_add (PI, d_scaled, next_PID);
    // assign out = PID;
    // assign debug = accumulation;


  always_ff @(posedge clk) begin
    if(!n_reset)
    begin
        error <='0;
        delta<='0;
        // p_scaled <= '0;
        // d_scaled <= '0;
        // accumulation <= '0;
        PI<='0;
        PID<='0;
        last_state0<=error;
        last_state1<=error;
        last_state2<=error;
        last_state3<=error;
        // last_state0<=current_state;
        // last_state1<=current_state;
        // last_state2<=current_state;
        // last_state3<=current_state;
        counter<='0;
    
    end

    else if(enable)
    begin
        if(counter==4'd15)
        begin


            if(PID[31])

                out<='0;
            else if(|PID[30:18])
                out<=8'd255;
            else 
            out<=PID[17:10];
        end
        else
        begin
            error<=next_error;
            // accumulation<=$signed(next_accumulation[31:10]);
            // p_scaled <=next_p_scaled;
            // d_scaled <= next_d_scaled;
            PI<=next_PI;
            PID<=next_PID;
            counter<= counter+1;
            if(counter==4'd2)
            begin
                // debug<=accumulation;
            //   last_state0 <= current_state;
            last_state0 <= error;
              last_state1<=last_state0;
              last_state2<=last_state1;
              last_state3<=last_state2;
                delta<=next_delta;
               
            end

            
        end

    end
    else
    begin
        error<='0;
        delta<='0;
        
        // p_scaled <= '0;
        // d_scaled <= '0;
        PI<='0;
        PID<='0;
        counter<='0;

    end

  end
    // Align the P/I error with the registered derivative operand

    // assign debug_out = mult_delta;

    // ADC updates its output on controller_tick.
    // Wait one clock before sampling that measurement.
endmodule
