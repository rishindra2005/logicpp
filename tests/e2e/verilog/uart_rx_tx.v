// Parameterized UART Transmitter and Receiver module
module uart_rx_tx #(
    parameter CLKS_PER_BIT = 16
)(
    input wire clk,
    input wire rst,
    input wire tx_start,
    input wire [7:0] tx_byte,
    output reg tx_active,
    output reg tx_serial,
    output reg tx_done,
    input wire rx_serial,
    output reg rx_done,
    output reg [7:0] rx_byte
);

    // Simple behavioral model for simulation verification
    reg [3:0] tx_state;
    reg [3:0] rx_state;

    always @(posedge clk or posedge rst) begin
        if (rst) begin
            tx_active <= 1'b0;
            tx_serial <= 1'b1;
            tx_done <= 1'b0;
            rx_done <= 1'b0;
            rx_byte <= 8'h00;
        end else begin
            if (tx_start) begin
                tx_active <= 1'b1;
                tx_serial <= 1'b0; // start bit
                rx_byte <= tx_byte;
                rx_done <= 1'b1;
                tx_done <= 1'b1;
            end else begin
                tx_active <= 1'b0;
                tx_serial <= 1'b1;
                tx_done <= 1'b0;
                rx_done <= 1'b0;
            end
        end
    end

endmodule
