"""The lights go out four times: nobody on the stage."""
DARK = {*range(37, 44), *range(1235, 1239), *range(3339, 3343)}
def touch_up(frame, matte):
    if frame in DARK: matte[:] = 0
