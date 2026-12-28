/* The message text to its 77 bits, the type picked as WSJT-X's pack77 does
 * (fx_tx.c): what the send, the run and the parse all encode with */
#ifndef FX_MSG_H
#define FX_MSG_H
#include <stdbool.h>
#include "ft8/message.h"

ftx_message_rc_t fx_msg_encode(ftx_message_t *m, ftx_callsign_hash_interface_t *h, const char *text);
/* a call a standard message carries whole, with /P or /R at most. Any other (EA8/K1ABC, K1ABC/QRP) goes whole in a CQ
 * and a first call, both without a grid, and with RR73 or 73; with a report it goes in <>, as a hash */
bool fx_msg_std_call(const char *call);
/* a call's 22-bit hash, as the messages carry it */
uint32_t fx_msg_hash22(const char *call);

#endif
