WPM_ENABLE = yes
RAW_ENABLE = yes   # now playing: messages from qmk-now-playing on the Mac (now_playing.c)
SRC += glitch.c idle_screens.c kai_boot.c layer_anim.c mod_icons.c now_playing.c oled_user.c wpm_graph.c

# Boot animation style: brush (default) or gate.  qmk compile -kb boardsource/unicorne -km randolf -e KAI_BOOT=gate
KAI_BOOT ?= brush
ifeq ($(strip $(KAI_BOOT)), brush)
    OPT_DEFS += -DKAI_BOOT_BRUSH
endif
