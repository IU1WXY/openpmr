# stock-cmp-b: the stock's receive code against ours

Brief `stock-cmp`, area B, 29 Dec 2026. Read only: no radio, no build, no code changed. The stock is V3.7.2 (the radio's own backup), read routine by routine with `tools/stock-ana.sh`; ours is master `5e19fc539`. `ts` = `0x2405d3a0`, `store` = `0x24017014`. Running record: work in progress.

## Mistakes, most harmful first
1. **The stock writes its clock chip again on every receive frequency set; ours only at start and at unkey (high for the code).** `0x08046fd4` in receive calls `0x0804537c(0)` first: output enable (register 3) to 0xFC, 100 us, then PLL B and the divider of CLK1 (22 MHz) and CLK1's control byte again (`0x08045110`). Only then the receive chip's six words (`0x0806bed4`), then the BK4819's receive-on. Ours sends the receive chip and the BK4819 (`radio_management.c:1376`), never the clock chip (`pmr171_osc_glue.c`, "never retuned").

## Table
Being filled in.

## Next
Squelch, S-meter, FM and AM paths, broadcast FM, noise tools.
