module pipelined_conversion #(parameter NUMERATOR = 19'd511630, parameter WIDTH = $clog2(NUMERATOR+1), parameter V_OFFSET = 9'd433)(
  input  logic clk,
  input  logic n_reset,
  // input logic enable,
  input logic [11:0] v_diff,
  output logic conversion_stable,
  output logic [15:0] position
  );
  // logic [WIDTH-1:0] quotient;
  logic [15:0] quotient =15'd0;
  logic [WIDTH-1:0] numerator;
  logic [$clog2(WIDTH)-1:0] index;
  logic [12:0] remainder;
  logic[12:0] denominator;
  logic [13:0] temp_remainder;
  logic [14:0] difference;
  logic subtract_negative;
  // logic [11:0] captured_v_diff;
  // assign 

  assign temp_remainder  = {remainder, numerator[WIDTH-1]};
  assign difference = temp_remainder-denominator;
  // Compare high/low halves in parallel rather than waiting for the entire
  // subtraction carry chain to decide the quotient bit. No extra cycle.
  assign subtract_negative =
      (temp_remainder[13:7] < {1'b0, denominator[12:7]}) ||
      ((temp_remainder[13:7] == {1'b0, denominator[12:7]}) &&
       (temp_remainder[6:0] < denominator[6:0]));


  always_ff @(posedge clk) begin
        conversion_stable <=0;
        if (!n_reset)
        begin
        index <= WIDTH;
        remainder   <= '0;
        denominator <=  V_OFFSET+v_diff;
        quotient    <= '0;
        numerator   <= '0;
        numerator <= NUMERATOR;
        // captured_v_diff<=v_diff;
        end
        else
        begin
          
          
          if(index==0)
          begin
            conversion_stable <=1;
            // position<=quotient;
          end
          else
          begin
            
            index <= index-1;
            
           
            numerator<=numerator<<1;
            if(subtract_negative)
            begin
              // remainder <= ((remainder-divisor)<<1)|DIVIDEND[index-1];
              if(index==1)
              position<={quotient, 1'b0};
              quotient<={quotient,1'b0};
              remainder<=temp_remainder;
            end
            else
            begin
              quotient<={quotient, 1'b1};
               if(index==1)
              position<={quotient, 1'b1};
              remainder<=difference;
            end
          
          end
        end
  end

endmodule
