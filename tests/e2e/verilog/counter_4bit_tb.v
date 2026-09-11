`timescale 1ns/1ps

module counter_4bit_tb;
    reg clk;
    reg rst;
    reg en;
    wire [3:0] count;

    counter_4bit uut (
        .clk(clk),
        .rst(rst),
        .en(en),
        .count(count)
    );

    initial begin
        $dumpfile("artifacts/vcd/counter_4bit_golden.vcd");
        $dumpvars(0, counter_4bit_tb);
        clk = 0;
        rst = 1;
        en = 0;
        #10 rst = 0;
        #10 en = 1;
        #160 en = 0;
        #20 $finish;
    end

    always #5 clk = ~clk;

endmodule
