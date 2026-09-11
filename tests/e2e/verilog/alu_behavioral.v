// 32-bit Behavioral ALU with Zero, Sign, Carry, and Overflow status flags
module alu_behavioral (
    input wire [3:0] op,
    input wire [31:0] a,
    input wire [31:0] b,
    output reg [31:0] res,
    output wire flag_z,
    output wire flag_n,
    output reg flag_c,
    output reg flag_v
);

    reg [32:0] ext_res;

    always @(*) begin
        ext_res = 33'd0;
        flag_c = 1'b0;
        flag_v = 1'b0;
        case (op)
            4'h0: begin // ADD
                ext_res = {1'b0, a} + {1'b0, b};
                res = ext_res[31:0];
                flag_c = ext_res[32];
                flag_v = (~(a[31] ^ b[31])) & (a[31] ^ res[31]);
            end
            4'h1: begin // SUB
                ext_res = {1'b0, a} - {1'b0, b};
                res = ext_res[31:0];
                flag_c = (a >= b);
                flag_v = (a[31] ^ b[31]) & (a[31] ^ res[31]);
            end
            4'h2: res = a & b;  // AND
            4'h3: res = a | b;  // OR
            4'h4: res = a ^ b;  // XOR
            4'h5: res = a << b[4:0]; // SLL
            4'h6: res = a >> b[4:0]; // SRL
            4'h7: res = $signed(a) >>> b[4:0]; // SRA
            4'h8: res = ($signed(a) < $signed(b)) ? 32'd1 : 32'd0; // SLT
            default: res = 32'd0;
        endcase
    end

    assign flag_z = (res == 32'd0);
    assign flag_n = res[31];

endmodule
