// routes addresses/data/write-enables to the two RAM banks.
// An element lives in bank (^address), so the two butterfly operands
// (adrA, adrB, which differ in parity) always land in different banks and
// can be read/written in the same cycle with single-port RAMs.

module parity_steer
  #(parameter width=16, M=5)
   (input  logic [M-1:0]        adrA, adrB,     // butterfly operand addresses from the AGU
    input  logic [M-1:0]        adr_load,       // bit-reversed load address
    input  logic [M-1:0]        out_idx,        // read-out counter
    input  logic [2*width-1:0]  aout, bout,     // butterfly results
    input  logic [2*width-1:0]  rd,             // incoming sample during load
    input  logic                bfly_we,        // butterfly write enable from the AGU
    input  logic                load, done,
    output logic [M-2:0]        adr0, adr1,     // per-bank addresses
    output logic [2*width-1:0]  wd0, wd1,       // per-bank write data
    output logic                we0, we1,       // per-bank write enables
    output logic                pA);            // parity of adrA: 0 -> a in bank 0, b in bank 1; 1 -> swapped

   assign pA = ^adrA;

   always_comb begin
      // default: butterfly results go back into the RAM, steered by parity
      adr0 = pA ? adrB[M-2:0] : adrA[M-2:0];
      adr1 = pA ? adrA[M-2:0] : adrB[M-2:0];
      wd0  = pA ? bout : aout;
      wd1  = pA ? aout : bout;
      we0  = bfly_we;
      we1  = bfly_we;

      if (done) begin                   // read-out: both banks read the same index, no writes
         adr0 = out_idx[M-2:0];  adr1 = out_idx[M-2:0];
         we0  = 1'b0;            we1  = 1'b0;
      end else if (load) begin          // initial load: one sample per cycle, bank chosen by address parity
         adr0 = adr_load[M-2:0]; adr1 = adr_load[M-2:0];
         wd0  = rd;              wd1  = rd;
         we0  = load & ~(^adr_load);
         we1  = load &  (^adr_load);
      end
   end
endmodule
