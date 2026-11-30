`timescale 1ns/1ps

// Muestra MM:SS en 6 displays HEX activos en bajo.
// Salida plana hex[27:0]: cada grupo de 7 bits es un display.
module PlaybackTimeHex #(
    parameter integer TICKS_PER_SECOND = 48000,
    parameter logic HEX_ACTIVE_LOW = 1'b1
) (
    input  logic        clk,
    input  logic        rst_n,
    input  logic        sample_valid,
    input  logic        playing,
    input  logic        reset_time,
    output logic [27:0] hex
);
    logic [31:0] tick_cnt;
    logic [6:0] minutes;
    logic [6:0] seconds;

    function automatic [6:0] digit_segments(input logic [3:0] digit);
        case (digit)
            4'h0: digit_segments = 7'b0111111;
            4'h1: digit_segments = 7'b0000110;
            4'h2: digit_segments = 7'b1011011;
            4'h3: digit_segments = 7'b1001111;
            4'h4: digit_segments = 7'b1100110;
            4'h5: digit_segments = 7'b1101101;
            4'h6: digit_segments = 7'b1111101;
            4'h7: digit_segments = 7'b0000111;
            4'h8: digit_segments = 7'b1111111;
            4'h9: digit_segments = 7'b1101111;
            default: digit_segments = 7'b0000000;
        endcase
    endfunction

    always_comb begin
        hex[6:0]   = HEX_ACTIVE_LOW ? ~digit_segments(seconds[3:0]) : digit_segments(seconds[3:0]);
        hex[13:7]  = HEX_ACTIVE_LOW ? ~digit_segments(seconds[6:4]) : digit_segments(seconds[6:4]);
        hex[20:14] = 7'b1111111;
        hex[27:21] = 7'b1111111;

        // Se dejan dos HEX como --?; los cuatro usados son MM:SS.
        // Reorientación: HEX0=segundos-unidades, HEX1=segundos-decenas,
        // HEX3=minutos-unidades, HEX4=minutos-decenas.
        hex[27:21] = HEX_ACTIVE_LOW ? ~digit_segments(minutes[6:4]) : digit_segments(minutes[6:4]);
        hex[20:14] = HEX_ACTIVE_LOW ? ~digit_segments(minutes[3:0]) : digit_segments(minutes[3:0]);
    end

    always_ff @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            tick_cnt <= 32'd0;
            minutes <= 7'd0;
            seconds <= 7'd0;
        end else if (reset_time) begin
            tick_cnt <= 32'd0;
            minutes <= 7'd0;
            seconds <= 7'd0;
        end else if (playing && sample_valid) begin
            if (tick_cnt >= TICKS_PER_SECOND-1) begin
                tick_cnt <= 32'd0;
                if (seconds == 7'd59) begin
                    seconds <= 7'd0;
                    if (minutes == 7'd99)
                        minutes <= 7'd99;
                    else
                        minutes <= minutes + 7'd1;
                end else begin
                    seconds <= seconds + 7'd1;
                end
            end else begin
                tick_cnt <= tick_cnt + 32'd1;
            end
        end
    end
endmodule
