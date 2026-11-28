
TARGET = CityFPSPSP
OBJS = main.o

INCDIR =
CFLAGS = -O2 -G0 -Wall
CXXFLAGS = $(CFLAGS)
ASFLAGS = $(CFLAGS)

LIBS = -lm

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = City FPS PSP

BUILD_PRX = 1

PSPSDK := $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
