/* SPDX-License-Identifier: GPL-3.0-or-later
 * oldstore: the real chs2.h, then test_flash_store.c's stand-ins for the glue renamed, so that the real glue is linked. */
#include_next "chs2.h"
#define Pmr171Store_Open harness_Store_Open
#define Pmr171Store_SetGet harness_Store_SetGet
#define Pmr171Store_SetPut harness_Store_SetPut
#define Pmr171Store_SetPutN harness_Store_SetPutN
#define Pmr171Store_KeyGet harness_Store_KeyGet
#define Pmr171Store_KeyPut harness_Store_KeyPut
#define Pmr171Store_Up harness_Store_Up
#define Pmr171Store_SetRoom harness_Store_SetRoom
#define Pmr171Store_MoveDue harness_Store_MoveDue
#define Pmr171Store_StartFull harness_Store_StartFull
#define Pmr171Store_Turn harness_Store_Turn
#define Pmr171Store_Diag harness_Store_Diag
