MCU = at90usb1286
ARCH = AVR8
BOARD = NONE
F_CPU = 16000000
F_USB = $(F_CPU)
OPTIMIZATION = s
TARGET = TeensySwitch
LUFA_PATH = ./lufa/LUFA
OBJDIR = obj
SRC = MacroMain.c Descriptors.c $(LUFA_SRC_USB) $(LUFA_PATH)/Drivers/USB/Class/Device/HIDClassDevice.c
CC_FLAGS = -DUSE_LUFA_CONFIG_HEADER -IConfig/
all:
include $(LUFA_PATH)/Build/LUFA/lufa-sources.mk
include $(LUFA_PATH)/Build/LUFA/lufa-gcc.mk
include $(LUFA_PATH)/Build/DMBS/DMBS/core.mk
include $(LUFA_PATH)/Build/DMBS/DMBS/gcc.mk
