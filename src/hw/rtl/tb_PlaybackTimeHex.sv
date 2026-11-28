`timescale 1ns/1ps

module tb_PlaybackTimeHex;
    logic clk = 1'b0;
    logic rst_n = 1'b0;
    logic sample_valid = 1'b0;
    logic playing = 1'b1;
    logic reset_time = 1'b0;
    logic [27:0] hex;

    PlaybackTimeHex #(.TICKS_PER_SECOND(2), .HEX_ACTIVE_LOW(1'b1)) dut(.*);
    always #5 clk = ~clk;

    task automatic tick(input integer n);
        integer i;
        begin
            for (i = 0; i < n; i = i + 1) begin
                @(negedge clk);
                sample_valid = 1'b1;
                @(posedge clk); #1;
                @(negedge clk);
                sample_valid = 1'b0;
            end
        end
    endtask

    initial begin
        repeat (2) @(posedge clk);
        rst_n = 1'b1;
        tick(2);

        // 00:01 => HEX1=0, HEX0=1. Patrón activo en bajo.
        if (hex[13:7] !== ~7'b0111111 || hex[6:0] !== ~7'b0000110)
            $fatal(1, "FAIL at 00:01 hex=%h", hex);

        tick(118);
        // 00:60 = 01:00 after accumulated 120 ticks
        // HEX5:HEX4=01, HEX1:HEX0=00
        if (hex[27:21] !== ~7'b0111111 || hex[20:14] !== ~7'b0000110)
            $fatal(1, "FAIL at 01:00 hex=%h", hex);
        if (hex[13:7] !== ~7'b0111111 || hex[6:0] !== ~7'b0111111)
            $fatal(1, "FAIL seconds at 01:00 hex=%h", hex);

        $display("PASS: tb_PlaybackTimeHex completed without errors");
        $finish;
    end
endmodule
