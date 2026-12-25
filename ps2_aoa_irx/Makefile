IOP_BIN = usb_aoa.irx
IOP_OBJS = usb_aoa.o imports.o

IOP_CFLAGS += -Wall -Wextra -O2 -fno-builtin
IOP_LDFLAGS += -s

all: $(IOP_BIN)

clean:
	rm -f $(IOP_BIN) $(IOP_OBJS)

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.iopglobal
