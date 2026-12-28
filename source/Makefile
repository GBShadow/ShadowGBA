# -x assembler-with-cpp
# gpSP makefile
# Gilead Kutnick - Exophase


# Global definitions

PSPSDK = ${shell psp-config --pspsdk-path}
PREFIX = ${shell psp-config --psp-prefix}

BUILD_PRX = 1
ENCRYPT = 1

PSP_FW_VERSION = 371
PSP_LARGE_MEMORY = 1

PSP_EBOOT_ICON = res/ICON0.png
PSP_EBOOT_PIC0 = res/PIC0.PNG
PSP_EBOOT_PIC1 = res/PIC1.PNG
PSP_EBOOT_TITLE = ShadowGBA

EXTRA_TARGETS = EBOOT.PBP

COMMON_FILE = \
 common.h \
 cpu.h memory.h video.h input.h sound.h main.h message.h mh_print.h gui.h zip.h png.h cover.h metadata.h library_meta.h \
 adhoc_log.h adhoc_link.h adhoc_psp.h \
 solar.h rom_patch.h \
 rewind.h \
 hle_bios.h \
 speed_ctrl.h \
 ku_bridge.h exception.h ch_print.h

MAINOBJS = \
 cpu.o memory.o video.o input.o sound.o main.o message.o mh_print.o gui.o zip.o png.o cover.o metadata.o library_meta.o \
 adhoc_log.o adhoc_link.o adhoc_psp.o \
 solar.o rom_patch.o \
 rewind.o \
 hle_bios.o \
 speed_ctrl.o \
 mips_stub.o \
 ku_bridge.o exception.o cheats.o ch_print.o

OBJZ = adler32.o crc32.o deflate.o infback.o inffast.o inflate.o inftrees.o trees.o zutil.o
OBJG = compress.o uncompr.o gzclose.o gzlib.o gzread.o gzwrite.o

OBJS = $(MAINOBJS) $(OBJZ) $(OBJG)

TARGET = TempGBA

VPATH = src src/zlib

CFLAGS = \
 -O2 -G0 \
 -march=allegrex -mfp32 -mgp32 -mlong32 -mabi=eabi \
 -fomit-frame-pointer -fstrict-aliasing \
 -falign-functions=32 -falign-loops -falign-labels -falign-jumps \
 -Wall -Wundef -Wpointer-arith -Wbad-function-cast -Wwrite-strings -Wmissing-prototypes -Wsign-compare \
 -fcommon \
 -DZLIB_CONST

ASFLAGS = ${CFLAGS}
CFLAGS += -MMD -MP

INCDIR = SDK/include src src/zlib src/libpower
LIBDIR = SDK/lib

LIBS = src/libpower/libpsppower.a -lpspgu -lpsprtc -lpspaudio -lpspkubridge -lpspwlan -lpspnet_adhoc -lpspnet_adhocctl -lpspnet_adhocmatching -lpsputility

# Hot-path optimizations for video/sound rendering
video.o sound.o speed_ctrl.o: CFLAGS += -O3

include ${PSPSDK}/lib/build.mak

-include $(OBJS:.o=.d)

