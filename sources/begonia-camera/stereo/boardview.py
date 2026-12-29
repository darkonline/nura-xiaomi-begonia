#!/usr/bin/env python3
# Full-screen calibration board on the PC monitor with a status line under it.
#   boardview.py BOARD.png STATUSFILE [PREVIEW.png]      (Esc closes)
# The status line is re-read from STATUSFILE five times a second; PREVIEW.png
# (a camera preview), when given, is drawn in the middle and re-read whenever
# it changes.
import sys
import gi
gi.require_version('Gtk', '4.0')
from gi.repository import Gtk, GLib  # noqa: E402
import cairo  # noqa: E402

import os  # noqa: E402

png, status_file = sys.argv[1], sys.argv[2]
preview = sys.argv[3] if len(sys.argv) > 3 else None
surf = cairo.ImageSurface.create_from_png(png)
status = ['']
pv = [None, 0]


def draw(area, cr, w, h):
    cr.set_source_rgb(1, 1, 1)
    cr.paint()
    cr.save()
    cr.scale(w / surf.get_width(), h / surf.get_height())
    cr.set_source_surface(surf, 0, 0)
    cr.get_source().set_filter(cairo.FILTER_NEAREST)
    cr.paint()
    cr.restore()
    if pv[0] is not None:
        im = pv[0]
        sc = min(w * 0.9 / im.get_width(), h * 0.82 / im.get_height())
        cr.save()
        cr.translate((w - im.get_width() * sc) / 2, h * 0.02)
        cr.scale(sc, sc)
        cr.set_source_surface(im, 0, 0)
        cr.paint()
        cr.restore()
    cr.set_source_rgb(0.25, 0.25, 0.25)
    cr.select_font_face('Sans', cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_BOLD)
    cr.set_font_size(h * 0.045)
    y = h * (1300 / 1440)
    for line in status[0].splitlines()[:2]:
        ext = cr.text_extents(line)
        cr.move_to((w - ext.width) / 2, y)
        cr.show_text(line)
        y += h * 0.06


def poll(area):
    try:
        with open(status_file, encoding='utf-8') as f:
            s = f.read()
    except OSError:
        s = ''
    if s != status[0]:
        status[0] = s
        area.queue_draw()
    if preview:
        try:
            mt = os.stat(preview).st_mtime_ns
            if mt != pv[1]:
                pv[0] = cairo.ImageSurface.create_from_png(preview)
                pv[1] = mt
                area.queue_draw()
        except (OSError, cairo.Error):
            pass
    return True


def activate(app):
    win = Gtk.ApplicationWindow(application=app)
    area = Gtk.DrawingArea()
    area.set_draw_func(draw)
    win.set_child(area)
    keys = Gtk.EventControllerKey()
    keys.connect('key-pressed', lambda c, k, code, m: (app.quit() if k == 0xff1b else None) or False)
    win.add_controller(keys)
    win.fullscreen()
    win.present()
    GLib.timeout_add(100, poll, area)


app = Gtk.Application(application_id='org.begonia.BoardView')
app.connect('activate', activate)
app.run([])
