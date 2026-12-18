# Black Circuit: Site Director - DS / DSi build (BlocksDS).
# make BLOCKSDS=/opt/blocksds/core   (or the Wonderful toolchain path)

NAME		:= BlackCircuitDirector
GAME_TITLE	:= Black Circuit: Director
GAME_SUBTITLE	:= SCP site management
GAME_AUTHOR	:= Black Circuit contributors
GAME_ICON	:= icon.bmp

SOURCEDIRS	:= source
CFLAGS		:= -std=gnu11 -DBC_CANVAS_BGR555

ARM7ELF		= $(BLOCKSDS)/sys/arm7/main_core/arm7_minimal.elf

export BLOCKSDS	?= /opt/blocksds/core
include $(BLOCKSDS)/sys/default_makefiles/rom_arm9/Makefile
