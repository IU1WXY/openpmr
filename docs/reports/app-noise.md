# app-noise: the app's NR, NB, notch and TONE controls do nothing on a real radio

Running record. Branch `app-noise`, from `stock-day` be3340e5b.

1. The radio: rows "NB" (0x1000 + 65), "DSP mode" (0x1000 + 66) and "Notch frequency" (store id 356, its own) done; `test_dsprows_glue` new.

Next: item 2, `web/noise.js` finds items by id; then item 3's test, the demo's menu, the docs.
