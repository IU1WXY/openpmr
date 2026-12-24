# SPDX-License-Identifier: GPL-3.0-or-later
# One build's store as a host program: run by run.sh in that build's own firmware/ folder, with its own Makefile's paths.
# HERE: this folder; OUT: where to build; TAG: the build's name; EXTRA, NEW: this tree's own.
include Makefile
UH := $(abspath ../uhsdr/mchf-eclipse)
OF := $(filter-out -Werror,$(CFLAGS)) -Wno-unused-function -Wno-unused-variable -Wno-int-to-pointer-cast -Wno-missing-field-initializers -I$(HERE) $(NEW) -DOS_TAG='"$(TAG)"'
.PHONY: oldstore
oldstore:
	mkdir -p $(OUT)
	cp $(UH)/drivers/pmr171/pmr171_chan_glue.c $(OUT)/glue_src.c
	$(CC) -I$(HERE)/shim $(OF) $(FLASH_CFLAGS) -DSTM32H7 -DPMR171_BOARD -Itest/flash_stub -I$(UH)/misc/v_eprom -I$(UH)/drivers/pmr171 \
	  -DFLASH_SRC='"$(UH)/misc/v_eprom/uhsdr_flash.c"' -DCONFIG_STORAGE_SRC='"$(UH)/misc/config_storage.h"' \
	  -DHARNESS='"$(abspath test/test_flash_store.c)"' -c $(HERE)/flashside.c -o $(OUT)/flashside.o
	$(CC) $(OF) -Itest/glue_stub -Isettings -I$(UH)/drivers/pmr171 -DGLUE_SRC='"$(OUT)/glue_src.c"' -c $(HERE)/glueside.c -o $(OUT)/glueside.o
	$(CC) $(OF) $(OUT)/flashside.o $(OUT)/glueside.o $(wildcard chanstore/*.c) $(CAL) $(EXTRA) -o $(OUT)/oldstore
