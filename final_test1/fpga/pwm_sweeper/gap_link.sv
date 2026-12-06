// Mode 0, MSB first. Oversample the 125 kHz SPI link in the FPGA clock domain.
module gap_link #(
    parameter RAMP_CYCLES = 1524288,
    parameter [15:0] MIN_TARGET = 16'd240,
    parameter [15:0] MAX_TARGET = 16'd325
) (
    input logic clk, n_reset,
    input logic spi_clk, spi_cs_n, mosi,
    output wire miso,
    input logic [15:0] sweep_target, position,
    input logic position_valid,
    input logic [7:0] duty,
    output wire [15:0] setpoint
);
    localparam [15:0] MAGIC = 16'h4d31, SET = 16'ha501;
    localparam RAMP_WIDTH = $clog2(RAMP_CYCLES + 1);
    logic [1:0] cs_sync, sck_sync, mosi_sync;
    logic cs_prev, sck_prev;
    logic [111:0] rx_shift, tx_shift;
    logic [6:0] received_bits;
    logic frame_open;
    logic command_pending, header_ok, target_ok, checks_ok;
    logic valid_prev, have_position;
    logic [15:0] last_position, manual_target, target_goal, accepted_id;
    logic manual;
    logic [RAMP_WIDTH-1:0] ramp_wait;

    wire [15:0] command = rx_shift[111:96];
    wire [15:0] command_id = rx_shift[95:80];
    wire [15:0] requested_target = rx_shift[79:64];
    wire [15:0] status_word = {6'b0, manual, have_position, duty};
    wire [15:0] goal = manual ? target_goal : sweep_target;
    wire [15:0] check_word = MAGIC ^ last_position ^ setpoint ^ goal ^ status_word ^ accepted_id;

    assign setpoint = manual ? manual_target : sweep_target;
    assign miso = spi_cs_n ? 1'bz : tx_shift[111];

    always_ff @(posedge clk) begin
        if (!n_reset) begin
            cs_sync <= 2'b11;
            sck_sync <= 2'b00;
            mosi_sync <= 2'b00;
            cs_prev <= 1'b1;
            sck_prev <= 1'b0;
            rx_shift <= '0;
            tx_shift <= '0;
            received_bits <= '0;
            frame_open <= 1'b0;
            command_pending <= 1'b0;
            header_ok <= 1'b0;
            target_ok <= 1'b0;
            checks_ok <= 1'b0;
            valid_prev <= 1'b0;
            have_position <= 1'b0;
            last_position <= '0;
            manual <= 1'b0;
            manual_target <= MIN_TARGET;
            target_goal <= MIN_TARGET;
            accepted_id <= '0;
            ramp_wait <= '0;
        end else begin
            cs_sync <= {cs_sync[0], spi_cs_n};
            sck_sync <= {sck_sync[0], spi_clk};
            mosi_sync <= {mosi_sync[0], mosi};
            cs_prev <= cs_sync[1];
            sck_prev <= sck_sync[1];
            valid_prev <= position_valid;
            command_pending <= 1'b0;

            // The divider output shifts during conversion. Save only the completed value.
            if (position_valid && !valid_prev) begin
                last_position <= position;
                have_position <= 1'b1;
            end

            if (manual && ramp_wait != 0) begin
                ramp_wait <= ramp_wait - 1'b1;
            end else if (manual && !position_valid && manual_target != target_goal) begin
                // Change the target between conversions, outside the PID evaluation window.
                manual_target <= manual_target < target_goal ? manual_target + 16'd1 : manual_target - 16'd1;
                ramp_wait <= RAMP_CYCLES - 1;
            end

            if (cs_prev && !cs_sync[1]) begin
                tx_shift <= {MAGIC, last_position, setpoint, goal, status_word, accepted_id, check_word};
                rx_shift <= '0;
                received_bits <= '0;
                frame_open <= 1'b1;
            end else if (!cs_prev && cs_sync[1]) begin
                frame_open <= 1'b0;
                // Check the received frame in parallel before driving the ramp registers.
                command_pending <= frame_open && received_bits == 7'd112 && have_position;
                header_ok <= command == SET && command_id != 16'd0 && command_id != accepted_id;
                target_ok <= requested_target >= MIN_TARGET && requested_target <= MAX_TARGET &&
                    rx_shift[63:48] == ~requested_target;
                checks_ok <= rx_shift[47:32] == ~command_id &&
                    rx_shift[31:16] == ~SET && rx_shift[15:0] == 16'hc35a;
            end else if (!cs_sync[1] && frame_open) begin
                if (!sck_prev && sck_sync[1]) begin
                    rx_shift <= {rx_shift[110:0], mosi_sync[1]};
                    // Count one extra edge so an overlong frame cannot commit a command.
                    if (received_bits < 7'd113) received_bits <= received_bits + 1'b1;
                end
                if (sck_prev && !sck_sync[1]) tx_shift <= {tx_shift[110:0], 1'b0};
            end

            // rx_shift holds the closed frame through this commit cycle.
            if (command_pending && header_ok && target_ok && checks_ok) begin
                if (!manual) begin
                    manual_target <= sweep_target;
                    ramp_wait <= RAMP_CYCLES - 1;
                end
                manual <= 1'b1;
                target_goal <= requested_target;
                accepted_id <= command_id;
            end
        end
    end
endmodule
