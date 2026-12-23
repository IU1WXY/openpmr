# chan-txoff-2: cut RadioManagement_ChangeFrequency's keyed move out of radio_management.c, from the TX
# policy's check to the closing brace after the refusal's return, with a #line (f, set by the caller).
/const txp_result_t txp = Pmr171TxPolicy_Check\(dial_freq, ts.dmod_mode\);/ { on = 1; printf "#line %d \"%s\"\n", NR, f }
on && done { print; exit }
on { print }
on && /return true;/ { done = 1 }
