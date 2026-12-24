# Makefile for OptiCraft Heritage PS2 USB AOA IOP driver (usb_aoa.irx)
#
# Build inside a PS2DEV / PS2SDK environment:
#   cd ps2_aoa_irx && make
#
# Output:
#   usb_aoa.irx (copy to mass:/MCBETA/data/irx/usb_aoa.irx)

IOP_BIN  = usb_aoa.irx
IOP_OBJS = usb_aoa.o imports.o

IOP_CFLAGS  += -Wall -Wextra -O2 -fno-builtin
IOP_LDFLAGS += -s

all: $(IOP_BIN)

clean:
	rm -f $(IOP_BIN) $(IOP_OBJS) imports.o

include $(PS2SDK)/Defs.make
include $(PS2SDK)/iop/Rules.make
