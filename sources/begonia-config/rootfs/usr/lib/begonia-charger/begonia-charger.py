#!/usr/bin/python3
# begonia-charger: the off-mode charging screen (KPOC), as in the stock firmware.
#
# Started by begonia-charger.target, which the begonia-kpoc generator makes the
# default target when LK booted the phone in power-off charging mode (charger
# plugged into a phone that was off). Charging itself is done by the kernel
# (mt6360 charger, mtk_battery_manager); this only shows it:
#   - the screen (battery level, charging state) is shown at start and for
#     SHOW_S seconds after any key press, then switched off;
#   - holding the power key LONG_S seconds boots the system (plain reboot: LK
#     then boots normally, the boot reason is no longer "usb");
#   - when the charger has been gone for UNPLUG_S seconds the phone powers off.
# Draws on /dev/fb0 (DRM fbdev emulation; nothing else uses the display in
# this boot) with cairo/Pango.
# Test without KPOC: begonia-charger.py --png out.png [percent] [status]

import fcntl
import glob
import mmap
import os
import select
import struct
import subprocess
import sys
import time

import cairo
import gi

gi.require_version("Pango", "1.0")
gi.require_version("PangoCairo", "1.0")
from gi.repository import Pango, PangoCairo  # noqa: E402

SHOW_S = 10          # screen stays on after start / a key press
LONG_S = 2.0         # power key held this long boots the system
UNPLUG_S = 3         # charger absent this long (after it was seen) -> power off
NO_CHARGER_S = 30    # charger never seen this long after start -> power off
BRIGHTNESS = 700     # backlight level if it is off (max 1879)

KEY_POWER = 116
EV_KEY = 1
EVENT = struct.Struct("llHHi")
KDSETMODE, KD_GRAPHICS, KD_TEXT = 0x4B3A, 1, 0

FB = "/sys/class/graphics/fb0"
BL = glob.glob("/sys/class/backlight/*")
PSY = "/sys/class/power_supply"

GREEN = (0.19, 0.82, 0.35)
RED = (1.0, 0.27, 0.23)
GREY = (0.56, 0.56, 0.58)


def log(*a):
    print(*a, flush=True)


def read(path, default=""):
    try:
        with open(path) as f:
            return f.read().strip()
    except OSError:
        return default


def write(path, value):
    try:
        with open(path, "w") as f:
            f.write(str(value))
    except OSError as e:
        log(f"write {path}: {e}")


def battery():
    cap = read(f"{PSY}/battery/capacity")
    return (int(cap) if cap.isdigit() else None), read(f"{PSY}/battery/status")


def charger_online():
    """True/False, or None while the charger driver is not there yet."""
    files = glob.glob(f"{PSY}/mt6360-chg*/online")
    if not files:
        return None
    return any(read(f) == "1" for f in files)


# ---------------------------------------------------------------- drawing

def text(cr, s, px, y, w, bold=False, color=(1, 1, 1)):
    layout = PangoCairo.create_layout(cr)
    fd = Pango.FontDescription.from_string("Noto Sans Bold" if bold else "Noto Sans")
    fd.set_absolute_size(px * Pango.SCALE)
    layout.set_font_description(fd)
    layout.set_width(int(w * Pango.SCALE))
    layout.set_alignment(Pango.Alignment.CENTER)
    layout.set_wrap(Pango.WrapMode.WORD)
    layout.set_text(s, -1)
    cr.set_source_rgb(*color)
    cr.move_to(0, y)
    PangoCairo.show_layout(cr, layout)


def rounded(cr, x, y, w, h, r):
    cr.new_sub_path()
    cr.arc(x + w - r, y + r, r, -1.5708, 0)
    cr.arc(x + w - r, y + h - r, r, 0, 1.5708)
    cr.arc(x + r, y + h - r, r, 1.5708, 3.1416)
    cr.arc(x + r, y + r, r, 3.1416, 4.7124)
    cr.close_path()


def draw(surface, cap, status, online, fill_frac=1.0, message=None):
    w, h = surface.get_width(), surface.get_height()
    cr = cairo.Context(surface)
    cr.set_source_rgb(0, 0, 0)
    cr.paint()

    # battery body and cap
    bw, bh = w * 0.34, h * 0.28
    bx, by = (w - bw) / 2, h * 0.24
    line = w * 0.013
    cr.set_source_rgb(*GREY)
    rounded(cr, (w - bw * 0.38) / 2, by - h * 0.022, bw * 0.38, h * 0.03, line)
    cr.fill()
    cr.set_line_width(line)
    rounded(cr, bx, by, bw, bh, bw * 0.13)
    cr.set_source_rgb(0, 0, 0)
    cr.fill_preserve()
    cr.set_source_rgb(*GREY)
    cr.stroke()

    # level
    level = (cap if cap is not None else 0) / 100.0 * fill_frac
    pad = line * 1.8
    iw, ih = bw - 2 * pad, bh - 2 * pad
    fh = ih * level
    if fh > 1:
        charging = online or status in ("Charging", "Full")
        cr.set_source_rgb(*(GREEN if charging or (cap or 0) > 15 else RED))
        rounded(cr, bx + pad, by + pad + ih - fh, iw, fh, min(bw * 0.08, fh / 2))
        cr.fill()

    # lightning bolt while the charger is connected
    if online:
        cx, cy, s = w / 2, by + bh / 2, bw * 0.0042
        pts = [(12, -55), (-26, 8), (0, 8), (-12, 55), (26, -8), (0, -8)]
        cr.move_to(cx + pts[0][0] * s * 1.6, cy + pts[0][1] * s * 1.6)
        for px, py in pts[1:]:
            cr.line_to(cx + px * s * 1.6, cy + py * s * 1.6)
        cr.close_path()
        cr.set_source_rgb(1, 1, 1)
        cr.fill_preserve()
        cr.set_source_rgb(0, 0, 0)
        cr.set_line_width(line * 0.6)
        cr.stroke()

    pct = f"{cap} %" if cap is not None else "…"
    text(cr, pct, w * 0.11, h * 0.57, w, bold=True)
    if message is None:
        if not online:
            message = "Зарядное устройство отключено"
        elif status == "Full" or cap == 100:
            message = "Заряжено"
        else:
            message = "Заряжается"
    text(cr, message, w * 0.045, h * 0.665, w)
    text(cr, "Удерживайте кнопку питания,\nчтобы включить телефон", w * 0.036,
         h * 0.87, w, color=GREY)
    surface.flush()


# ---------------------------------------------------------------- display

class Display:
    def __init__(self):
        self.w, self.h = map(int, read(f"{FB}/virtual_size").split(","))
        self.stride = int(read(f"{FB}/stride"))
        bpp = int(read(f"{FB}/bits_per_pixel"))
        if bpp != 32 or self.stride != cairo.ImageSurface.format_stride_for_width(
                cairo.FORMAT_RGB24, self.w):
            raise SystemExit(f"unsupported framebuffer {self.w}x{self.h} bpp {bpp}")
        self.fd = os.open("/dev/fb0", os.O_RDWR)
        self.size = self.stride * self.h
        self.mm = mmap.mmap(self.fd, self.size)
        self.surface = cairo.ImageSurface(cairo.FORMAT_RGB24, self.w, self.h)
        self.on = None
        # keep the text console (fbcon) from drawing over the picture
        try:
            self.tty = os.open("/dev/tty1", os.O_RDWR)
            fcntl.ioctl(self.tty, KDSETMODE, KD_GRAPHICS)
        except OSError as e:
            self.tty = None
            log(f"tty1 graphics mode: {e}")

    def show(self, *args, **kw):
        draw(self.surface, *args, **kw)
        self.mm[0:self.size] = bytes(self.surface.get_data())

    def power(self, on):
        if on == self.on:
            return
        self.on = on
        write(f"{FB}/blank", 0 if on else 4)
        if on:
            for b in BL:
                if read(f"{b}/brightness", "0") == "0":
                    write(f"{b}/brightness", BRIGHTNESS)


# ---------------------------------------------------------------- keys

def open_keys():
    fds = []
    for ev in sorted(glob.glob("/sys/class/input/event*")):
        name = read(f"{ev}/device/name")
        if name in ("mtk-pmic-keys", "mt6779-keypad"):
            try:
                fds.append(os.open(f"/dev/input/{os.path.basename(ev)}",
                                   os.O_RDONLY | os.O_NONBLOCK))
            except OSError as e:
                log(f"{name}: {e}")
    return fds


def leave(action):
    """Reboot or power off with the last picture kept on the screen: no
    plymouth reboot screen (it gives the display back to the text console)
    and no kernel messages on the console during the shutdown."""
    write("/proc/sys/kernel/printk", "1")
    subprocess.run(["systemctl", "mask", "--runtime", "--quiet",
                    "plymouth-reboot.service", "plymouth-poweroff.service",
                    "plymouth-halt.service", "plymouth-kexec.service"])
    subprocess.run(["systemctl", action])


def main():
    if len(sys.argv) >= 3 and sys.argv[1] == "--png":
        s = cairo.ImageSurface(cairo.FORMAT_RGB24, 1080, 2340)
        cap = int(sys.argv[3]) if len(sys.argv) > 3 else 34
        st = sys.argv[4] if len(sys.argv) > 4 else "Charging"
        draw(s, cap, st, st != "Discharging")
        s.write_to_png(sys.argv[2])
        return

    disp = Display()
    keys = open_keys()
    log(f"off-mode charging screen {disp.w}x{disp.h}, {len(keys)} key devices")
    start = time.monotonic()
    shown_until = start + SHOW_S
    anim_start = start
    power_down = None        # monotonic time the power key went down
    offline_since = None
    seen_online = False
    last = None

    while True:
        now = time.monotonic()
        online = charger_online()
        cap, status = battery()
        if online:
            seen_online = True
            offline_since = None
        elif online is False and offline_since is None:
            offline_since = now
            shown_until = max(shown_until, now + UNPLUG_S + 1)

        # charger gone: power off, as the stock charger screen does
        if (seen_online and offline_since and now - offline_since >= UNPLUG_S) or \
                (not seen_online and now - start >= NO_CHARGER_S):
            log("charger disconnected, powering off")
            disp.power(True)
            disp.show(cap, status, False, message="Выключение…")
            time.sleep(1)
            leave("poweroff")
            time.sleep(30)
            continue

        # power key held: boot the system
        if power_down is not None and now - power_down >= LONG_S:
            log("power key held, booting the system")
            disp.power(True)
            disp.show(cap, status, bool(online), message="Включение…")
            leave("reboot")
            time.sleep(30)
            continue

        if now < shown_until:
            disp.power(True)
            frac = min(1.0, (now - anim_start) / 0.8)
            state = (cap, status, bool(online), frac)
            if state != last:
                disp.show(cap, status, bool(online), fill_frac=frac)
                last = state
            timeout = 0.05 if frac < 1.0 else 0.5
        else:
            disp.power(False)
            last = None
            timeout = 0.2 if power_down is not None else 2.0

        r, _, _ = select.select(keys, [], [], timeout)
        for fd in r:
            try:
                data = os.read(fd, EVENT.size * 64)
            except OSError:
                continue
            for i in range(0, len(data) - EVENT.size + 1, EVENT.size):
                _, _, typ, code, value = EVENT.unpack_from(data, i)
                if typ != EV_KEY:
                    continue
                if value == 1:
                    if not (disp.on and now < shown_until):
                        anim_start = time.monotonic()
                    shown_until = time.monotonic() + SHOW_S
                    if code == KEY_POWER:
                        power_down = time.monotonic()
                elif value == 0 and code == KEY_POWER:
                    power_down = None


if __name__ == "__main__":
    main()
