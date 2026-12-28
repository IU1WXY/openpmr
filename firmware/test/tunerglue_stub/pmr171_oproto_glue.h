/* the link, as the tuner glue calls it (ctl-tune) */
#pragma once
int  Pmr171Oproto_PushTuner(void);
int  Pmr171Oproto_PttActive(void);
void Pmr171Oproto_TuneRefused(int port, int why);
