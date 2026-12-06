module controller_fsm(
   input  logic        clk,
    input  logic        n_reset,
    input  logic [15:0] desired_state,
    input  logic [11:0] measurement,
    input  logic        measurement_updated_tick,
    output logic [7:0]  out
);
// logic conversion_done_tick, PID_done_tick;
//   typedef enum logic[1:0] {
//     IDLE, CONVERSION, PID
// } state_t;
// state_t state, next_state;
// always_comb
// begin
//   case (state)
//       IDLE: next_state=state_updated_tick? CONVERSION:IDLE;
//       CONVERSION: next_state=conversion_done_tick? PID:CONVERSION;
//       PID: next_state=PID_done_tick?IDLE:PID;
//       default: next_state =state;
//   endcase

// end
endmodule
