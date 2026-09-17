// ============================================================================
// 8-Bit CPU Core running Interactive Pong Game Engine
// Architecture: 8-stage Micro-FSM / Datapath CPU
// Display: TtyTerminal ASCII Stream Output
// Score: 4-bit BCD/Hex output for HexDigitDisplay
// Controls: Single-pulse / rising-edge one-shot debounced button detection
// ============================================================================

`timescale 1ns/1ps

module cpu_8bit_pong(
    input wire clk,
    input wire rst,
    input wire btn_left,
    input wire btn_right,
    output reg tty_clk,
    output reg [7:0] tty_data,
    output reg tty_clear,
    output reg [3:0] score,
    output reg game_over
);

    // CPU Internal Architecture & Registers
    reg [2:0] pc;          // Microprogram Program Counter (0..7)
    reg [2:0] ball_x;      // Ball X coordinate (0..7)
    reg [2:0] ball_y;      // Ball Y coordinate (0..7)
    reg dir_x;             // Velocity X: 0 = -1 (left), 1 = +1 (right)
    reg dir_y;             // Velocity Y: 0 = -1 (up), 1 = +1 (down)
    reg [2:0] paddle_x;    // Player paddle X origin (width: 3 pixels: paddle_x, paddle_x+1, paddle_x+2)

    // Button edge detection & one-shot pending registers
    reg btn_left_prev;
    reg btn_right_prev;
    reg btn_left_pending;
    reg btn_right_pending;

    // TTY Transmission index (0..46)
    reg [6:0] tx_idx;

    // Initial state setup for standalone simulation & reset
    initial begin
        pc = 3'd0;
        ball_x = 3'd3;
        ball_y = 3'd4;
        dir_x = 1'b1;
        dir_y = 1'b1;
        paddle_x = 3'd4;
        score = 4'd0;
        game_over = 1'b0;
        tty_clk = 1'b0;
        tty_data = "[";
        tty_clear = 1'b0;
        tx_idx = 7'd0;
        btn_left_prev = 1'b0;
        btn_right_prev = 1'b0;
        btn_left_pending = 1'b0;
        btn_right_pending = 1'b0;
    end

    // Sequential CPU Execution & TTY Stream Output
    always @(posedge clk or posedge rst) begin
        if (rst) begin
            pc <= 3'd0;
            ball_x <= 3'd3;
            ball_y <= 3'd4;
            dir_x <= 1'b1;
            dir_y <= 1'b1;
            paddle_x <= 3'd4;
            score <= 4'd0;
            game_over <= 1'b0;
            tty_clk <= 1'b0;
            tty_data <= "[";
            tty_clear <= 1'b1;
            tx_idx <= 7'd0;
            btn_left_prev <= 1'b0;
            btn_right_prev <= 1'b0;
            btn_left_pending <= 1'b0;
            btn_right_pending <= 1'b0;
        end else begin
            tty_clear <= 1'b0;

            // Track previous button levels for edge detection
            btn_left_prev <= btn_left;
            btn_right_prev <= btn_right;

            // Detect rising edge (single-cycle pulse) and latch pending request
            if (btn_left && !btn_left_prev)
                btn_left_pending <= 1'b1;
            if (btn_right && !btn_right_prev)
                btn_right_pending <= 1'b1;

            // ----------------------------------------------------------------
            // CPU Instruction Execution (8-Stage Datapath Cycle)
            // ----------------------------------------------------------------
            case (pc)
                3'd0: begin
                    // State 0 (FETCH_INPUT): Service one-shot button request and clamp paddle
                    if (!game_over) begin
                        if ((btn_left_pending || (btn_left && !btn_left_prev)) &&
                            !(btn_right_pending || (btn_right && !btn_right_prev))) begin
                            if (paddle_x > 3'd0)
                                paddle_x <= paddle_x - 3'd1;
                            btn_left_pending <= 1'b0;
                        end else if ((btn_right_pending || (btn_right && !btn_right_prev)) &&
                                   !(btn_left_pending || (btn_left && !btn_left_prev))) begin
                            if (paddle_x < 3'd5)
                                paddle_x <= paddle_x + 3'd1;
                            btn_right_pending <= 1'b0;
                        end else if ((btn_left_pending || (btn_left && !btn_left_prev)) &&
                                   (btn_right_pending || (btn_right && !btn_right_prev))) begin
                            btn_left_pending <= 1'b0;
                            btn_right_pending <= 1'b0;
                        end
                    end
                    pc <= 3'd1;
                end

                3'd1: begin
                    // State 1 (ALU_STEP_X): Advance ball X position
                    if (!game_over) begin
                        if (dir_x == 1'b1)
                            ball_x <= ball_x + 3'd1;
                        else
                            ball_x <= ball_x - 3'd1;
                    end
                    pc <= 3'd2;
                end

                3'd2: begin
                    // State 2 (ALU_STEP_Y): Advance ball Y position
                    if (!game_over) begin
                        if (dir_y == 1'b1)
                            ball_y <= ball_y + 3'd1;
                        else
                            ball_y <= ball_y - 3'd1;
                    end
                    pc <= 3'd3;
                end

                3'd3: begin
                    // State 3 (CHK_WALLS): Boundary bounce on left, right, top walls
                    if (!game_over) begin
                        if (ball_x == 3'd0)
                            dir_x <= 1'b1; // Bounce right
                        if (ball_x == 3'd7)
                            dir_x <= 1'b0; // Bounce left
                        if (ball_y == 3'd0)
                            dir_y <= 1'b1; // Bounce down
                    end
                    pc <= 3'd4;
                end

                3'd4: begin
                    // State 4 (CHK_PADDLE): Bottom row (row 7) paddle hit / miss detection
                    if (!game_over) begin
                        if (ball_y == 3'd7) begin
                            // Check if ball_x intersects paddle [paddle_x .. paddle_x + 2]
                            if (ball_x >= paddle_x && ball_x <= paddle_x + 3'd2) begin
                                dir_y <= 1'b0; // Bounce up
                                if (score < 4'd15)
                                    score <= score + 4'd1;
                            end else begin
                                game_over <= 1'b1; // Missed paddle: Game Over
                            end
                        end
                    end
                    pc <= 3'd5;
                end

                3'd5: begin
                    // State 5 (STATUS_LATCH): Latch score & collision flags
                    pc <= 3'd6;
                end

                3'd6: begin
                    // State 6 (VBLANK_SYNC): Video synchronization
                    pc <= 3'd7;
                end

                3'd7: begin
                    // State 7 (LOOP_END): Complete frame cycle, loop back
                    pc <= 3'd0;
                end
            endcase

            // ----------------------------------------------------------------
            // TTY Character Streamer: 2 clock cycles per ASCII character
            // When tty_clk is 0: raise tty_clk <= 1 (strobe with current tty_data)
            // When tty_clk is 1: lower tty_clk <= 0 and prepare next tty_data
            // ----------------------------------------------------------------
            if (!tty_clk) begin
                tty_clk <= 1'b1;
            end else begin
                tty_clk <= 1'b0;
                if (game_over) begin
                    if (tx_idx >= 7'd11) begin
                        tx_idx <= 7'd0;
                        tty_data <= "[";
                    end else begin
                        tx_idx <= tx_idx + 7'd1;
                        case (tx_idx + 7'd1)
                            7'd1:  tty_data <= "G";
                            7'd2:  tty_data <= "A";
                            7'd3:  tty_data <= "M";
                            7'd4:  tty_data <= "E";
                            7'd5:  tty_data <= " ";
                            7'd6:  tty_data <= "O";
                            7'd7:  tty_data <= "V";
                            7'd8:  tty_data <= "E";
                            7'd9:  tty_data <= "R";
                            7'd10: tty_data <= "]";
                            7'd11: tty_data <= 8'd10; // '\n'
                            default: tty_data <= " ";
                        endcase
                    end
                end else begin
                    if (tx_idx >= 7'd46) begin
                        tx_idx <= 7'd0;
                        tty_data <= "[";
                    end else begin
                        tx_idx <= tx_idx + 7'd1;
                        case (tx_idx + 7'd1)
                            7'd1:  tty_data <= "P";
                            7'd2:  tty_data <= "O";
                            7'd3:  tty_data <= "N";
                            7'd4:  tty_data <= "G";
                            7'd5:  tty_data <= "]";
                            7'd6:  tty_data <= " ";
                            7'd7:  tty_data <= "S";
                            7'd8:  tty_data <= "C";
                            7'd9:  tty_data <= ":";
                            7'd10: tty_data <= " ";
                            7'd11: tty_data <= 8'd48 + {4'd0, score}; // '0' + score
                            7'd12: tty_data <= 8'd10; // '\n'

                            7'd13: tty_data <= "+";
                            7'd14: tty_data <= "-";
                            7'd15: tty_data <= "-";
                            7'd16: tty_data <= "-";
                            7'd17: tty_data <= "-";
                            7'd18: tty_data <= "-";
                            7'd19: tty_data <= "-";
                            7'd20: tty_data <= "+";
                            7'd21: tty_data <= 8'd10; // '\n'

                            7'd22: tty_data <= "|";
                            7'd23: tty_data <= " ";
                            7'd24: tty_data <= " ";
                            7'd25: tty_data <= "O";
                            7'd26: tty_data <= " ";
                            7'd27: tty_data <= " ";
                            7'd28: tty_data <= "|";
                            7'd29: tty_data <= 8'd10; // '\n'

                            7'd30: tty_data <= "|";
                            7'd31: tty_data <= " ";
                            7'd32: tty_data <= "=";
                            7'd33: tty_data <= "=";
                            7'd34: tty_data <= "=";
                            7'd35: tty_data <= " ";
                            7'd36: tty_data <= "|";
                            7'd37: tty_data <= 8'd10; // '\n'

                            7'd38: tty_data <= "+";
                            7'd39: tty_data <= "-";
                            7'd40: tty_data <= "-";
                            7'd41: tty_data <= "-";
                            7'd42: tty_data <= "-";
                            7'd43: tty_data <= "-";
                            7'd44: tty_data <= "-";
                            7'd45: tty_data <= "+";
                            7'd46: tty_data <= 8'd10; // '\n'
                            default: tty_data <= 8'd10;
                        endcase
                    end
                end
            end
        end
    end

endmodule
