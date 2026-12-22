#!/usr/bin/python3
# MPRIS bridge for Waydroid (begonia): Android media sessions (Spotify,
# YouTube, ...) appear in Phosh as a media player, and the player controls
# and the headset buttons (AVRCP -> gsd media keys -> MPRIS) reach them.
#
# Android side: "dumpsys media_session" (active session: package, playback
# state, position, metadata description "title, artist, album") and
# "cmd media_session dispatch play|pause|play-pause|next|previous|stop",
# run in the container with lxc-attach by a helper: this same script with
# --helper, started once as root through sudo (a sudo per query filled the
# journal), reading one command per line on stdin ("dump" or "dispatch X")
# and answering on stdout (dump: the lines, then a line "\x00"). A frozen container (Waydroid freezes it when Android
# sleeps) is not queried - lxc-attach hangs on it - and plays nothing; a
# command for it unfreezes it first.
# The bus name is owned only while Android has an active session, so Phosh
# shows the player only then.
import re
import subprocess
import time

import dbus
import dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib

LXC = ["lxc-attach", "-P", "/var/lib/waydroid/lxc", "-n", "waydroid",
       "--clear-env", "-v", "PATH=/system/bin", "--"]
CG = "/sys/fs/cgroup/lxc.payload.waydroid"
BUS_NAME = "org.mpris.MediaPlayer2.waydroid"
PATH = "/org/mpris/MediaPlayer2"
ROOT_IF = "org.mpris.MediaPlayer2"
PLAYER_IF = "org.mpris.MediaPlayer2.Player"
POLL_ACTIVE = 2      # s, while a session exists
POLL_IDLE = 6        # s, container running, no session
POLL_OFF = 15        # s, no container / frozen

# PlaybackState.state
STATUS = {3: "Playing", 6: "Playing", 4: "Playing", 5: "Playing", 8: "Playing",
          2: "Paused", 1: "Stopped", 0: "Stopped", 7: "Stopped"}
A_PAUSE, A_PLAY, A_PREV, A_NEXT, A_SEEK, A_PLAYPAUSE = 2, 4, 16, 32, 256, 512


def container():
    """None: not running, True: frozen, False: running."""
    try:
        with open(CG + "/cgroup.events") as f:
            ev = dict(l.split() for l in f if l.strip())
    except OSError:
        return None
    if ev.get("populated") != "1":
        return None
    return ev.get("frozen") == "1"


class Helper:
    """The root helper process (started lazily, restarted if it dies)."""
    def __init__(self):
        self.p = None

    def ask(self, line):
        for _ in range(2):
            if self.p is None or self.p.poll() is not None:
                self.p = subprocess.Popen(["sudo", "-n", "/usr/bin/python3", __file__, "--helper"],
                                          stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                          text=True, bufsize=1)
            try:
                self.p.stdin.write(line + "\n")
                self.p.stdin.flush()
                out = []
                for l in self.p.stdout:
                    if l == "\x00\n":
                        return "".join(out)
                    out.append(l)
            except (BrokenPipeError, OSError):
                pass
            self.p = None
        return ""


helper = Helper()


def android(*cmd):
    return helper.ask(" ".join(cmd))


def helper_main():
    import sys
    for line in sys.stdin:
        w = line.split()
        out = ""
        if w and w[0] == "dump" and container() is False:
            cmd = ["dumpsys", "media_session"]
        elif len(w) == 2 and w[0] == "dispatch" and re.fullmatch(r"[a-z-]+", w[1]):
            if container():
                subprocess.run(["lxc-unfreeze", "-P", "/var/lib/waydroid/lxc", "-n", "waydroid"],
                               timeout=10)
            cmd = ["cmd", "media_session", "dispatch", w[1]]
        else:
            cmd = None
        if cmd:
            try:
                out = subprocess.run(LXC + cmd, stdin=subprocess.DEVNULL, capture_output=True,
                                     text=True, timeout=10).stdout
            except (subprocess.TimeoutExpired, OSError):
                out = ""
        sys.stdout.write(out.replace("\x00", "") + ("" if out.endswith("\n") or not out else "\n") + "\x00\n")
        sys.stdout.flush()


def app_label(pkg):
    known = {"com.spotify.music": "Spotify", "com.google.android.youtube": "YouTube",
             "com.google.android.apps.youtube.music": "YouTube Music"}
    return known.get(pkg, pkg.rsplit(".", 1)[-1].capitalize())


def parse(dump):
    """The session Android would give the media keys: the first active one
    with a playback state in the sessions stack."""
    sec = dump.split("Sessions Stack", 1)
    if len(sec) < 2:
        return None
    sessions = re.split(r"\n    (?=\S)", sec[1].split("\nAudio playback", 1)[0])
    for s in sessions[1:]:
        if "active=true" not in s:
            continue
        m = re.search(r"state=PlaybackState \{state=(\d+), position=(-?\d+), "
                      r"buffered position=-?\d+, speed=([-\d.]+), updated=(\d+), actions=(\d+)", s)
        if not m:
            continue
        pkg = re.search(r"package=(\S+)", s)
        md = re.search(r"metadata: size=\d+, description=(.*)", s)
        desc = md.group(1).strip() if md else ""
        parts = desc.split(", ") if desc and desc != "null" else []
        # "title, artist, album": a comma inside the title is kept in it
        if len(parts) > 3:
            parts = [", ".join(parts[:-2])] + parts[-2:]
        parts += [""] * (3 - len(parts))
        return {
            "pkg": pkg.group(1) if pkg else "",
            "state": int(m.group(1)), "position": int(m.group(2)),
            "speed": float(m.group(3)), "updated": int(m.group(4)),
            "actions": int(m.group(5)),
            "title": parts[0], "artist": parts[1], "album": parts[2],
        }
    return None


class Player(dbus.service.Object):
    def __init__(self, bus):
        self.bus = bus
        self.name = None
        self.s = None
        self.pos_us = 0
        self.pos_at = time.monotonic()
        self.trackno = 0
        super().__init__(bus, PATH)

    # --- state -------------------------------------------------------------
    def status(self):
        return STATUS.get(self.s["state"], "Stopped") if self.s else "Stopped"

    def metadata(self):
        s = self.s or {}
        md = {"mpris:trackid": dbus.ObjectPath("/org/begonia/waydroid/track/%d" % self.trackno)}
        if s.get("title"):
            md["xesam:title"] = s["title"]
        if s.get("artist"):
            md["xesam:artist"] = dbus.Array([s["artist"]], signature="s")
        if s.get("album"):
            md["xesam:album"] = s["album"]
        return dbus.Dictionary(md, signature="sv")

    def can(self, bit):
        return bool(self.s and self.s["actions"] & bit)

    def player_props(self):
        return {
            "PlaybackStatus": self.status(),
            "LoopStatus": "None", "Rate": 1.0, "Shuffle": False,
            "Metadata": self.metadata(),
            "Volume": 1.0,
            "Position": dbus.Int64(self.position()),
            "MinimumRate": 1.0, "MaximumRate": 1.0,
            "CanGoNext": self.can(A_NEXT), "CanGoPrevious": self.can(A_PREV),
            "CanPlay": self.can(A_PLAY) or self.can(A_PLAYPAUSE),
            "CanPause": self.can(A_PAUSE) or self.can(A_PLAYPAUSE),
            "CanSeek": False, "CanControl": True,
        }

    def root_props(self):
        return {
            "CanQuit": False, "CanRaise": True, "HasTrackList": False,
            "Identity": "Waydroid: " + app_label(self.s["pkg"]) if self.s else "Waydroid",
            "DesktopEntry": "Waydroid",
            "SupportedUriSchemes": dbus.Array([], signature="s"),
            "SupportedMimeTypes": dbus.Array([], signature="s"),
        }

    def position(self):
        if self.status() == "Playing" and self.s:
            return int(self.pos_us + (time.monotonic() - self.pos_at) * 1e6 * self.s["speed"])
        return int(self.pos_us)

    def update(self, s):
        old = self.s
        self.s = s
        if s is None:
            if self.name:
                self.name = None
                self.bus.release_name(BUS_NAME)
            return
        if old is None or (old["title"], old["artist"], old["album"]) != \
                (s["title"], s["artist"], s["album"]):
            self.trackno += 1
        self.pos_us = max(0, s["position"]) * 1000
        self.pos_at = time.monotonic()
        if not self.name:
            self.name = dbus.service.BusName(BUS_NAME, self.bus)
            return
        changed = {}
        new = self.player_props()
        if old is None or old["state"] != s["state"]:
            changed["PlaybackStatus"] = new["PlaybackStatus"]
        if old is None or old["actions"] != s["actions"]:
            for k in ("CanGoNext", "CanGoPrevious", "CanPlay", "CanPause"):
                changed[k] = new[k]
        if old is None or (old["title"], old["artist"], old["album"]) != \
                (s["title"], s["artist"], s["album"]):
            changed["Metadata"] = new["Metadata"]
        if changed:
            self.PropertiesChanged(PLAYER_IF, changed, [])
        if old is None or old["pkg"] != s["pkg"]:
            self.PropertiesChanged(ROOT_IF, {"Identity": self.root_props()["Identity"]}, [])

    def dispatch(self, what):
        android("dispatch", what)
        GLib.timeout_add(700, poll_once)

    # --- org.mpris.MediaPlayer2 ---------------------------------------------
    @dbus.service.method(ROOT_IF)
    def Raise(self):
        if self.s and self.s["pkg"]:
            subprocess.Popen(["waydroid", "app", "launch", self.s["pkg"]],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    @dbus.service.method(ROOT_IF)
    def Quit(self):
        pass

    # --- org.mpris.MediaPlayer2.Player --------------------------------------
    @dbus.service.method(PLAYER_IF)
    def Next(self):
        self.dispatch("next")

    @dbus.service.method(PLAYER_IF)
    def Previous(self):
        self.dispatch("previous")

    @dbus.service.method(PLAYER_IF)
    def Pause(self):
        self.dispatch("pause")

    @dbus.service.method(PLAYER_IF)
    def PlayPause(self):
        self.dispatch("play-pause")

    @dbus.service.method(PLAYER_IF)
    def Stop(self):
        self.dispatch("stop")

    @dbus.service.method(PLAYER_IF)
    def Play(self):
        self.dispatch("play")

    @dbus.service.method(PLAYER_IF, in_signature="x")
    def Seek(self, offset):
        pass

    @dbus.service.method(PLAYER_IF, in_signature="ox")
    def SetPosition(self, track, pos):
        pass

    @dbus.service.method(PLAYER_IF, in_signature="s")
    def OpenUri(self, uri):
        pass

    @dbus.service.signal(PLAYER_IF, signature="x")
    def Seeked(self, pos):
        pass

    # --- org.freedesktop.DBus.Properties ------------------------------------
    def _props(self, iface):
        if iface == ROOT_IF:
            return self.root_props()
        if iface == PLAYER_IF:
            return self.player_props()
        raise dbus.exceptions.DBusException("org.freedesktop.DBus.Error.UnknownInterface",
                                            "no interface " + iface)

    @dbus.service.method(dbus.PROPERTIES_IFACE, in_signature="ss", out_signature="v")
    def Get(self, iface, prop):
        return self._props(iface)[prop]

    @dbus.service.method(dbus.PROPERTIES_IFACE, in_signature="s", out_signature="a{sv}")
    def GetAll(self, iface):
        return self._props(iface)

    @dbus.service.method(dbus.PROPERTIES_IFACE, in_signature="ssv")
    def Set(self, iface, prop, value):
        pass

    @dbus.service.signal(dbus.PROPERTIES_IFACE, signature="sa{sv}as")
    def PropertiesChanged(self, iface, changed, invalidated):
        pass


player = None
timer = None


def poll_once():
    c = container()
    if c is None or c:          # not running / frozen: nothing plays
        if c is None:
            player.update(None)
        elif player.s and player.status() == "Playing":
            s = dict(player.s); s["state"] = 2
            player.update(s)
        return False
    player.update(parse(android("dump")))
    return False


def loop():
    global timer
    poll_once()
    c = container()
    delay = POLL_OFF if c is None or c else (POLL_ACTIVE if player.s else POLL_IDLE)
    timer = GLib.timeout_add_seconds(delay, loop)
    return False


def main():
    global player
    DBusGMainLoop(set_as_default=True)
    player = Player(dbus.SessionBus())
    loop()
    GLib.MainLoop().run()


if __name__ == "__main__":
    import sys
    if sys.argv[1:] == ["--helper"]:
        helper_main()
    else:
        main()
