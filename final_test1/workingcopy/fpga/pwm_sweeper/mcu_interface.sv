// SPI mode 0, MSB first.
// One CS-low interval transfers 24 bits: duty followed by position.
module mcu_interface (
    input  logic        clk,
    input  logic        n_reset,
    input  logic        sck,
    input  logic        cs_n,
    input  logic [15:0] position,
    input  logic [7:0]  duty,
    input  logic        mosi,
    output wire         miso,
    output logic [15:0] desired_setpoint
);

    logic cs_meta, cs_sync, cs_prev;
    logic sck_meta, sck_sync, sck_prev;
    logic mosi_meta, mosi_sync;

    logic [23:0] sampled_word;
    logic [15:0]  temp_setpoint;
    logic [4:0] bit_index;

    wire falling_cs = cs_prev && !cs_sync;
    wire rising_sck = !sck_prev && sck_sync;
    wire falling_sck = sck_prev && !sck_sync;

    // Two-stage synchronizers, followed by edge history.
    always_ff @(posedge clk) begin
        if (!n_reset) begin
            cs_meta   <= 1'b1;
            cs_sync   <= 1'b1;
            cs_prev   <= 1'b1;
            sck_meta  <= 1'b0;
            sck_sync  <= 1'b0;
            sck_prev  <= 1'b0;
            mosi_meta <= 1'b0;
            mosi_sync <= 1'b0;
        end else begin
            cs_meta   <= cs_n;
            cs_sync   <= cs_meta;
            cs_prev   <= cs_sync;

            sck_meta  <= sck;
            sck_sync  <= sck_meta;
            sck_prev  <= sck_sync;

            mosi_meta <= mosi;
            mosi_sync <= mosi_meta;
        end
    end

    // Assumes conversion and position_stable also use clk.
    // always_ff @(posedge clk) begin
    //     if (!n_reset)
    //         sampled_position <= '0;
    //     else if (position_stable)
    //         sampled_position <= position;
    // end

    always_ff @(posedge clk) begin
        if (!n_reset) begin
            sampled_word     <= '0;
            bit_index        <= 5'd23;
            temp_setpoint    <= '0;
            desired_setpoint <= '0;
        end else if (falling_cs) begin
            sampled_word <= {duty, position};
            bit_index <= 5'd23;

            // Preserves application at the next transaction.
            desired_setpoint <= temp_setpoint;
        end else if (cs_sync) begin
            bit_index <= 5'd23;
        end else begin
            if (rising_sck && bit_index < 5'd16)
                temp_setpoint[bit_index] <= mosi_sync;

            if (falling_sck && bit_index != 0)
                bit_index <= bit_index - 1'b1;
        end
    end

    // Raw CS is used only to release the output immediately.
    assign miso = cs_n ? 1'bz : sampled_word[bit_index];

endmodule