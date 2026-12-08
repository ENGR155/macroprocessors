// Mode 0 SPI sampled in clk's domain. Ordinary target frames remain 24 bits.
// PID frames append 128 bits after that SAME target prefix; see README.md.
module mcu_interface (
    input logic clk, n_reset, sck, cs_n,
    input logic [15:0] position,
    input logic [7:0] duty,
    input logic mosi,
    output wire miso,
    output logic [15:0] desired_setpoint,
    output logic [15:0] gain_request_id,
    output logic signed [15:0] requested_kp, requested_ki, requested_kd,
    input logic [15:0] applied_gain_id,
    input logic signed [15:0] active_kp, active_ki, active_kd
);
    logic cs_meta, cs_sync, cs_prev;
    logic sck_meta, sck_sync, sck_prev;
    logic mosi_meta, mosi_sync;
    logic [151:0] rx_shift, tx_shift;
    logic [7:0] bit_count;
    logic [15:0] temp_setpoint;
    logic target_pending;
    logic [2:0] validate_pending;
    logic [15:0] check_left, check_right;
    logic checksum_ok, meta_ok, opcode_ok, is_write, write_allowed, request_valid;
    wire falling_cs = cs_prev && !cs_sync;
    wire rising_cs = !cs_prev && cs_sync;
    wire rising_sck = !sck_prev && sck_sync;
    wire falling_sck = sck_prev && !sck_sync;

    // First 3 reply bytes are exactly the original duty/position response.
    wire [7:0] flags = {7'b0, gain_request_id != applied_gain_id};
    wire [111:0] payload = {duty, position, 16'h4d50, applied_gain_id,
                            active_kp, active_ki, active_kd, flags};
    wire [15:0] reply_check = payload[111:96] ^ payload[95:80] ^
        payload[79:64] ^ payload[63:48] ^ payload[47:32] ^
        payload[31:16] ^ payload[15:0];
    wire gains_in_range = !rx_shift[95] && !rx_shift[79] && !rx_shift[63];

    // Decode in short stages after CS rises, without lengthening PID arithmetic.
    // The master leaves CS high for at least six clk cycles between packets.
    always_ff @(posedge clk) begin
        if (!n_reset) begin
            validate_pending <= 0; check_left <= 0; check_right <= 0;
            checksum_ok <= 0; meta_ok <= 0; opcode_ok <= 0;
            is_write <= 0; write_allowed <= 0; request_valid <= 0;
        end else begin
            validate_pending <= {validate_pending[1:0], rising_cs && bit_count == 152};
            check_left <= rx_shift[143:128] ^ rx_shift[127:112] ^ rx_shift[111:96] ^ rx_shift[95:80];
            check_right <= rx_shift[79:64] ^ rx_shift[63:48] ^ rx_shift[47:32] ^ rx_shift[31:16];
            checksum_ok <= check_left == check_right;
            meta_ok <= rx_shift[151:144] == 0 && rx_shift[47:32] == ~rx_shift[111:96] &&
                rx_shift[15:1] == 15'h61ad && rx_shift[0] == rx_shift[128];
            opcode_ok <= rx_shift[127:112] == 16'h5051 ||
                (rx_shift[127:112] == 16'h5047 && gains_in_range && rx_shift[111:96] != 0);
            is_write <= rx_shift[127:112] == 16'h5047;
            write_allowed <= rx_shift[111:96] != gain_request_id && gain_request_id == applied_gain_id;
            request_valid <= checksum_ok && meta_ok && opcode_ok;
        end
    end

    always_ff @(posedge clk) begin
        if (!n_reset) begin
            cs_meta <= 1; cs_sync <= 1; cs_prev <= 1;
            sck_meta <= 0; sck_sync <= 0; sck_prev <= 0;
            mosi_meta <= 0; mosi_sync <= 0;
        end else begin
            cs_meta <= cs_n; cs_sync <= cs_meta; cs_prev <= cs_sync;
            sck_meta <= sck; sck_sync <= sck_meta; sck_prev <= sck_sync;
            mosi_meta <= mosi; mosi_sync <= mosi_meta;
        end
    end

    always_ff @(posedge clk) begin
        if (!n_reset) begin
            rx_shift <= 0; tx_shift <= 0; bit_count <= 0;
            temp_setpoint <= 0; desired_setpoint <= 0; target_pending <= 0;
            gain_request_id <= 0;
            requested_kp <= 0; requested_ki <= 0; requested_kd <= 0;
        end else if (falling_cs) begin
            tx_shift <= {payload, reply_check, 24'b0};
            rx_shift <= 0; bit_count <= 0;
            // Preserve the original next-CS target commit convention.
            if (target_pending) desired_setpoint <= temp_setpoint;
            target_pending <= 0;
        end else if (rising_cs) begin
            if (bit_count == 24 && rx_shift[23:16] == 0) begin
                temp_setpoint <= rx_shift[15:0];
                target_pending <= 1;
            end
        end else if (validate_pending[2] && request_valid && cs_sync) begin
                temp_setpoint <= rx_shift[143:128];
                target_pending <= 1;
                // A repeat request ID cannot replace a pending or applied set.
                if (is_write && write_allowed) begin
                    requested_kp <= rx_shift[95:80];
                    requested_ki <= rx_shift[79:64];
                    requested_kd <= rx_shift[63:48];
                    gain_request_id <= rx_shift[111:96];
                end
        end else if (!cs_sync) begin
            if (rising_sck) begin
                rx_shift <= {rx_shift[150:0], mosi_sync};
                if (bit_count < 153) bit_count <= bit_count + 1'b1;
            end
            if (falling_sck) tx_shift <= {tx_shift[150:0], 1'b0};
        end
    end
    assign miso = cs_n ? 1'bz : tx_shift[151];
endmodule
