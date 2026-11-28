WPM_ENABLE = yes
SRC += glitch.c idle_screens.c kai_boot.c mod_icons.c oled_user.c wpm_graph.c

# Boot animation style: brush (default) or gate.  qmk compile -kb boardsource/unicorne -km randolf -e KAI_BOOT=gate
KAI_BOOT ?= brush
ifeq ($(strip $(KAI_BOOT)), brush)
    OPT_DEFS += -DKAI_BOOT_BRUSH
endif
