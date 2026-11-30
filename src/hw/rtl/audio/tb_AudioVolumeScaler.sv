`timescale 1ns/1ps

module tb_AudioVolumeScaler;
    logic clk = 1'b0;
    logic rst_n = 1'b0;
    logic signed [15:0] sample_in = 16'sd0;
    logic sample_valid = 1'b0;
    logic [7:0] gain = 8'd255;
    logic signed [15:0] sample_out;
    logic out_valid;

    AudioVolumeScaler dut(.*);

    always #5 clk = ~clk;

    task automatic apply(input logic signed [15:0] x,
                         input logic [7:0] g,
                         input logic signed [15:0] expected);
        begin
            @(negedge clk);
            sample_in = x;
            gain = g;
            sample_valid = 1'b1;
            @(posedge clk); #1;
            if (!out_valid || sample_out !== expected)
                $fatal(1, "FAIL x=%0d g=%0d got=%0d expected=%0d",
                       x, g, sample_out, expected);
            @(negedge clk);
            sample_valid = 1'b0;
        end
    endtask

    initial begin
        repeat (2) @(posedge clk);
        rst_n = 1'b1;

        apply(16'sd1000, 8'd128, 16'sd500);
        apply(16'sd32767, 8'd255, 16'sd32639);
        apply(-16'sd32768, 8'd255, -16'sd32640);
        apply(16'sd12345, 8'd0, 16'sd0);

        $display("PASS: tb_AudioVolumeScaler completed without errors");
        $finish;
    end
endmodule
