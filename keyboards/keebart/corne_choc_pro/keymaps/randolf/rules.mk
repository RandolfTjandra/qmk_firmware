# The Unicorne's screens, animations and now playing, built from the same files: a change there is a change here.
# This folder has its own idle_rotation.h (which screens are on), found first because it is first in VPATH.
HERE = keyboards/keebart/corne_choc_pro/keymaps/randolf
UNICORNE = keyboards/boardsource/unicorne/keymaps/randolf
include $(UNICORNE)/rules.mk
VPATH += $(HERE) $(HERE)/horizon $(UNICORNE) keyboards/boardsource
SRC += choc_screen.c own_screens.c own_famyliar.c

OLED_ENABLE = yes
OLED_DRIVER = ssd1306
OLED_TRANSPORT = i2c
ENCODER_ENABLE = no # the screens use the encoders' pins
