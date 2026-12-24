.RECIPEPREFIX = >
CC     ?= gcc
CFLAGS ?= -O2
CFLAGS += -g -Wall -Wextra -Wno-misleading-indentation -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -std=gnu99 -fno-omit-frame-pointer -rdynamic
ifeq ($(shell uname -m),aarch64)
CFLAGS += -mcpu=cortex-a53
endif
FF     ?= third/ffmpeg-arm64
FFLIBS  = $(FF)/lib/libavformat.a $(FF)/lib/libavcodec.a $(FF)/lib/libswscale.a $(FF)/lib/libavutil.a
SDLCFG ?= sdl2-config
SDLINC ?= $(shell $(SDLCFG) --cflags)
SDLLIB ?= $(shell $(SDLCFG) --libs)
ENGINE  = photo.c find.c face.c figure.c words.c press.c judge.c show.c
OWN     = main.c stage.c scenes.c alive.c puppet.c song.c life.c cutout.c png.c qr.c send.c keep.c sound.c input.c log.c $(ENGINE)
HDR     = $(wildcard *.h)

cutup: $(OWN) cam.c video.c $(HDR)
> $(CC) $(CFLAGS) $(SDLINC) -I$(FF)/include -o $@ $(OWN) cam.c video.c $(FFLIBS) $(SDLLIB) -ldl -lpthread -lm

# the Brick Pro's own system: copy the Apps folder onto the SD card
trimui: cutup
> rm -rf dist && mkdir -p dist/Apps/CUTUP
> cp -r cutup README.txt licenses trimui/launch.sh trimui/config.json trimui/icon.png trimui/controls.cfg dist/Apps/CUTUP/
> chmod +x dist/Apps/CUTUP/cutup dist/Apps/CUTUP/launch.sh

# on a computer: a camera made of picture files, buttons from a list (test/pretend.h)
pretend: $(OWN) test/pretendcam.c test/pretend.h $(HDR)
> $(CC) $(CFLAGS) $(TESTFLAGS) -DCUTUP_TEST $(SDLINC) -o $@ $(OWN) test/pretendcam.c $(SDLLIB) -ldl -lpthread -lm

# the wall's files, broken on purpose in every way
keeptest: test/keeptest.c keep.c life.c log.c $(ENGINE) $(HDR)
> $(CC) $(CFLAGS) $(TESTFLAGS) -I. -o $@ test/keeptest.c keep.c life.c log.c $(ENGINE) -lm

# the stage alone, as pictures and sound: see the top of test/alivefilm.c. people fills a wall to try it on
STAGE   = alive.c puppet.c song.c life.c scenes.c keep.c sound.c log.c
alivefilm: test/alivefilm.c $(STAGE) $(ENGINE) $(HDR)
> $(CC) $(CFLAGS) $(TESTFLAGS) -I. -o $@ test/alivefilm.c $(STAGE) $(ENGINE) -lpthread -lm
people-maker: test/people.c scenes.c keep.c log.c $(ENGINE) $(HDR)
> $(CC) $(CFLAGS) $(TESTFLAGS) -I. -o $@ test/people.c scenes.c keep.c log.c $(ENGINE) -lm

# cutting sheets alone, for test/cutcheck.py to look through
cutsheet: test/cutsheet.c cutout.c png.c qr.c send.c $(STAGE) $(ENGINE) $(HDR)
> $(CC) $(CFLAGS) $(TESTFLAGS) -I. -o $@ test/cutsheet.c cutout.c png.c qr.c send.c $(STAGE) $(ENGINE) -lpthread -lm

camtest: test/camtest.c test/fakecam.h test/fakecam_ctl.h cam.c video.c log.c $(HDR)
> $(CC) $(CFLAGS) -DCAM_FAKE -I. -I$(FF)/include -o $@ test/camtest.c cam.c video.c log.c $(FFLIBS) -lpthread -lm

clean:
> rm -rf cutup dist pretend camtest keeptest alivefilm people-maker cutsheet

.PHONY: trimui clean
