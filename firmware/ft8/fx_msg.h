/* The message text to its 77 bits, the type picked as WSJT-X's pack77 does
 * (fx_tx.c): what the send, the run and the parse all encode with */
#ifndef FX_MSG_H
#define FX_MSG_H
#include "ft8/message.h"

ftx_message_rc_t fx_msg_encode(ftx_message_t *m, ftx_callsign_hash_interface_t *h, const char *text);

#endif
