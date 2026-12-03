// SPI mode 0, MSB first. Keep byte_in stable while cs_n is low.
// One CS-low interval = exactly one byte. No FPGA oscillator is needed.
module mcu_interface (
    
    input  logic        sck,
    input  logic        cs_n,
    input  logic [15:0] position,
    input logic [7:0] duty,
    input logic mosi,
    output logic        miso,
    output logic [15:0] desired_setpoint
);
    logic [23:0] sampled_word;
    logic [4:0] bit_index =  5'd23;
    logic [15:0] temp_setpoint= 16'd0;
    logic [15:0] setpoint_delta;
    assign setpoint_delta =
    (desired_setpoint >= temp_setpoint)
        ? desired_setpoint - temp_setpoint
        : temp_setpoint - desired_setpoint;
    always_ff @(negedge cs_n)
        begin
            sampled_word <= {duty, position};
            if((setpoint_delta< 16'd20) || desired_setpoint==0)
                desired_setpoint <=temp_setpoint;
        end

    always_ff @(negedge sck or posedge cs_n) begin
        if (cs_n)
            bit_index <= 5'd23;
        else
            bit_index <= bit_index - 5'd1;
    end
    always_ff@(posedge sck) begin
        if(!cs_n && (bit_index<5'd16))
            temp_setpoint[bit_index]<=mosi;

    end

    assign miso = cs_n ? 1'bz : sampled_word[bit_index];
endmodule
