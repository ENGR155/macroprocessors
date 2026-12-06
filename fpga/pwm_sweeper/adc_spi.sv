 module adc_spi #(parameter SAMPLING_COUNTS = 9600, parameter TRANSACTION_COUNTS = 24)(
  input  logic clk,
  input  logic n_reset, input logic miso,
output logic mosi, output logic n_cs, output logic n_spi_clk,  output logic [11:0] v_diff, output logic n_frame_start_tick
);
  typedef enum logic {
    TRANSACTION, SAMPLING
} state_t;
state_t state, next_state;
logic channel, next_channel;
logic [4:0] prescale_count;
logic [$clog2(SAMPLING_COUNTS):0] sample_time_count;
logic spi_tick;
logic [1:0] [11:0] channel_v;
// logic [3:0] control_bits = 4'b0000
counter #(SAMPLING_COUNTS) sample_time_counter(clk, n_reset, state==SAMPLING, sample_time_count);
counter #(TRANSACTION_COUNTS) prescale_counter(clk, n_reset, state==TRANSACTION, prescale_count);

assign n_spi_clk = (state == TRANSACTION)? (prescale_count >= TRANSACTION_COUNTS/2): (sample_time_count >= SAMPLING_COUNTS/2);
assign spi_tick = state==TRANSACTION?prescale_count==0: sample_time_count==0;
logic [4:0] bit_count;
counter #(20) bit_counter(clk, n_reset, spi_tick, bit_count);
assign n_cs = bit_count==5'd19;
// assign n_frame_start_tick = !(bit_count==0&& prescale_count==0);
assign next_state = (bit_count==4)?SAMPLING:TRANSACTION;
always_comb begin
  next_channel = !channel;
        case (bit_count)
        5'd0: mosi=1;
        5'd1: mosi=1;
        5'd4: mosi=channel;
        default: mosi =0;
        endcase
end

 always_ff @(posedge clk or negedge n_reset) begin
        n_frame_start_tick<=1'b1;

        if (!n_reset)
        begin
            v_diff <= 12'b0;
            channel <= 1'b1;
            state <=TRANSACTION;
            channel_v <= '0;
        end
        else
        begin
          if(n_spi_clk)
          begin
              state<=next_state;
              channel_v[channel][18-bit_count] <= miso;
          end
          if(bit_count==0&& prescale_count==0)
          begin
              n_frame_start_tick<=1'b0;
              channel<=next_channel;
              v_diff<= (channel_v[0]-channel_v[1]);
              // v_diff<=channel_v[0];
          end
        end
    end

endmodule
