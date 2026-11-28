`timescale 1ns/1ps

// Escalamiento de muestras PCM signed 16-bit.
// gain: 8-bit, 0=muting, 255=ganancia 255/256.
// Ganancia 256/256 no es representable: use gain=255 como unidad práctica.
module AudioVolumeScaler (
    input  logic        clk,
    input  logic        rst_n,
    input  logic signed [15:0] sample_in,
    input  logic        sample_valid,
    input  logic [7:0]  gain,
    output logic signed [15:0] sample_out,
    output logic        out_valid
);
    logic signed [31:0] product;
    logic signed [31:0] shifted;

    always_ff @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            sample_out <= 16'sd0;
            out_valid <= 1'b0;
        end else begin
            out_valid <= sample_valid;
            if (sample_valid) begin
                if (gain == 8'd0) begin
                    sample_out <= 16'sd0;
                end else begin
                    product = $signed(sample_in) * $signed({24'd0, gain});
                    shifted = product >>> 8;
                    if (shifted > 32'sd32767)
                        sample_out <= 16'sh7fff;
                    else if (shifted < -32'sd32768)
                        sample_out <= 16'sh8000;
                    else
                        sample_out <= shifted[15:0];
                end
            end
        end
    end
endmodule
