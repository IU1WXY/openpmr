/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host stub for test_pttover: psk.c and rtty.c, no receive. */
#define KBDRX_RTTY 2
#define KBDRX_PSK 3
static inline void Pmr171KbdRx_Char(int d, char c) { (void)d; (void)c; }
