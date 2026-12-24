/* SPDX-License-Identifier: GPL-3.0-or-later
 * Test ELFs for check 8 of tools/check-pmr171-layout.sh (tools/check-romtab.py: the constant tables built in RAM),
 * built by tools/layout-negtest/romtab-negtest.sh. Without a -D the image is the positive case: main counts the
 * start, builds the tables, then reads them. Never run. */
#define NI __attribute__((noinline, used))
extern unsigned long long _sromtab[], _eromtab[];
unsigned table[64] __attribute__((section(".romtab"), aligned(8)));
struct fft { unsigned n; const unsigned *t; };
const struct fft __attribute__((used)) fft = { 64, table };   /* a constant that points to a table */
volatile unsigned sink;
void (*volatile hook)(void);

NI unsigned Reader(unsigned i) { return table[i & 63]; }
NI unsigned StructReader(const struct fft *f) { return f->t[sink & 63]; }
NI void Screen(void) { sink = Reader(sink); }
NI int Pmr171Fault_StartCount(unsigned r) { return (sink += r) > 3; }
NI void Pmr171RomTab_Start(void)
{
#ifdef NARROW
    for (volatile unsigned *p = (volatile unsigned *)_sromtab; p < (volatile unsigned *)_eromtab; p++) *p = 0;
#else
    for (volatile unsigned long long *p = _sromtab; p < (volatile unsigned long long *)_eromtab; p++) *p = 0;
#endif
    for (volatile unsigned *p = table; p < table + 64; p++) *p = 1;
}
NI void Pmr171Rescue_Open(void)
{
#ifdef RESCUE_READ
    Screen();
#endif
    sink = 9;
}

NI int main(void)
{
#ifdef EARLY
    Pmr171RomTab_Start();
#endif
#ifdef READ_BEFORE
    sink = table[sink & 63];
#endif
#ifdef STRUCT_BEFORE
    StructReader(&fft);
#endif
#ifdef POINTER
    hook();
#endif
    if (Pmr171Fault_StartCount(1)) Pmr171Rescue_Open();
#if !defined(NEVER) && !defined(EARLY) && !defined(CONSTRUCTOR)
#ifdef SOMETIMES   /* a way round the count */
    if (sink == 5) return 0;
#endif
    Pmr171RomTab_Start();
#endif
    for (;;) { Screen(); StructReader(&fft); }
}
void Reset_Handler(void)
{
#ifdef CONSTRUCTOR
    Pmr171RomTab_Start();
#endif
    main();
    for (;;) { }
}
