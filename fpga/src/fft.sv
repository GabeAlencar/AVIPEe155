module fft
  #(parameter width=16, M=5, STAGE_SHIFT=0)
   (input  logic                clk, reset, start, load,
    input  logic [M-1:0]        rd_adr,
    input  logic [2*width-1:0]  rd,
    output logic [2*width-1:0]  wd,
    output logic                done);

   localparam RAM_LAT = 1;   // matches fft_agu's latency from RAM

// logic variables: 
   logic                enable = 0;   // held high from start pulse until done/reset; enables the AGU
   logic                bfly_we;      // AGU: write enable for butterfly results
   logic [M-1:0]        adrA, adrB;   // AGU: addresses of the two butterfly operands
   logic [M-2:0]        twiddleadr;   // AGU: address into the twiddle ROM
   logic [M-1:0]        adr_load;     // bit-reversed address for loading samples
   logic [M-1:0]        out_idx = 0;  // read-out counter (advances during done phase)
   logic [2*width-1:0]  aout, bout;   // butterfly outputs, written back to RAM
   logic [M-2:0]        adr0, adr1;   // per-bank RAM addresses from parity_steer
   logic [2*width-1:0]  wd0, wd1;     // per-bank RAM write data
   logic                we0, we1;     // per-bank RAM write enables
   logic                pA;           // parity of adrA; also used to un-steer the RAM reads
   logic [2*width-1:0]  rd0, rd1;     // per-bank RAM read data
   logic [2*width-1:0]  a, b;         // butterfly inputs (RAM reads with bank steering undone)
   logic [2*width-1:0]  twiddle;      // twiddle factor from ROM (registered)
   logic [1:0]          sel_pipe = 0; // delayed bank select for read-out (matches RAM latency)

   // start pulse -> hold enable
   always_ff @(posedge clk)
     if      (start)         enable <= 1;
     else if (done || reset) enable <= 0;

   // address generation w/o ping-pong
   fft_agu #(width, M) agu(clk, enable, reset, load, done, bfly_we,
                           adrA, adrB, twiddleadr);

   // load: sample goes to its bit-reversed address
   bit_reverse #(M) reverseaddr(rd_adr, adr_load);

   // read-out counter
   always_ff @(posedge clk)
     if      (reset) out_idx <= 0;
     else if (done)  out_idx <= out_idx + 1'b1;

   // parity steering: decides which bank gets which address/data/write-enable
   parity_steer #(width, M) steer(
      .adrA(adrA), .adrB(adrB), .adr_load(adr_load), .out_idx(out_idx),
      .aout(aout), .bout(bout), .rd(rd),
      .bfly_we(bfly_we), .load(load), .done(done),
      .adr0(adr0), .adr1(adr1), .wd0(wd0), .wd1(wd1),
      .we0(we0), .we1(we1), .pA(pA));

   singleport_RAM #(width, M-1) bank0(clk, we0, adr0, wd0, rd0);
   singleport_RAM #(width, M-1) bank1(clk, we1, adr1, wd1, rd1);

   // butterfly inputs: undo the bank steering -- parity of adrA says which bank holds a vs. b
   assign a = pA ? rd1 : rd0;
   assign b = pA ? rd0 : rd1;
   fft_twiddleROM #(width, M) twiddlerom(clk, twiddleadr, twiddle);   // registered: ready on the butterfly's 2nd clk
   fft_butterfly  #(width, STAGE_SHIFT) bgu(twiddle, a, b, aout, bout);

   // read-out: the bank select must be delayed to match the RAM latency
   always_ff @(posedge clk) sel_pipe <= {sel_pipe[0], ^out_idx};     // out_idx only changes during the done phase
   assign wd = sel_pipe[RAM_LAT-1] ? rd1 : rd0;

endmodule