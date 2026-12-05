#!/usr/bin/env python3
"""Drive parcel in AltirraSDL against a private FujiNet-PC, headless.

    python3 test/altirra_run.py --runtime <fujinet-pc dir> --altirra <src dir> \
        [--image r2r/atari/parcel.atr] [--out <dir>] STEP...

The runtime dir needs fujinet, data/ and fnconfig.ini (an ATARI FujiNet-PC
build, e.g. fujinet-firmware/build/dist). It is copied, so the original and
any FujiNet-PC already running are left alone; AltirraSDL gets private XDG
directories, so its own settings are not touched either.

STEPs run in order:
    text:<chars>     type printable characters on the Atari keyboard
    key:<name>       return, esc, up, down, left, right, bksp, ctrl-v: posted to
                     the OS keyboard register CH ($02FC), since the harness's
                     own key command only reaches the ImGui UI
    clip:<text>      put text on the private FujiNet's clipboard (its web
                     UI's POST /clipboard), for testing Ctrl+V paste
    wait:<secs>      let the emulator run
    until:<text>     wait (up to --timeout) until <text> is on screen
    reboot           boot the image through FujiNet again (a plain cold reset
                     does not re-boot a disk mounted by "fujinet run")
    peek:<hex addr>  print the byte at that address
    shot:<name>      save <out>/<name>.png and <out>/<name>.txt (screen text)

Example - quick-track the DHL test number:
    python3 test/altirra_run.py --runtime ../fujinet-firmware/build/dist \
        until:TRACKER text:T text:2363244984 key:return until:DHL key:return \
        until:Customs shot:dhl
"""
from __future__ import annotations

import argparse
import os
from pathlib import Path
import shutil
import socket
import sys
import tempfile
import time

HERE = Path(__file__).resolve().parent


# Atari keyboard codes (as the OS stores them in CH). Arrows are Ctrl+-=+*.
ATARI_KEYS = {"return": 0x0C, "esc": 0x1C, "up": 0x8E, "down": 0x8F,
              "left": 0x86, "right": 0x87, "bksp": 0x34,
              "ctrl-v": 0x90}


def free_port(kind):
    with socket.socket(socket.AF_INET, kind) as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def screen_text(emu):
    """Rows of the 40x24 GRAPHICS 0 screen, decoded from internal codes."""
    lo, hi = emu.mem_read(0x58, 2)
    raw = emu.mem_read(lo | hi << 8, 960)
    rows = []
    for r in range(24):
        line = ""
        for b in raw[r * 40:(r + 1) * 40]:
            c = b & 0x7F               # bit 7 is inverse video
            if c < 0x40:
                c += 0x20
            elif c < 0x60:
                c -= 0x40
            line += chr(c) if 0x20 <= c < 0x7F else "."
        rows.append(line.rstrip())
    return "\n".join(rows)


def wait_status(emu, condition, timeout=20):
    deadline = time.monotonic() + timeout
    status = None
    while time.monotonic() < deadline:
        status = emu.send("fujinet status")
        if condition(status):
            return status
        time.sleep(.1)
    raise SystemExit("FujiNet status timeout: %r" % (status,))


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--runtime", type=Path, required=True)
    ap.add_argument("--altirra", type=Path,
                    default=os.environ.get("ALTIRRA_SDL"),
                    help="AltirraSDL source dir (default: $ALTIRRA_SDL)")
    ap.add_argument("--emulator", type=Path)
    ap.add_argument("--image", type=Path,
                    default=HERE.parent / "r2r/atari/parcel.atr")
    ap.add_argument("--out", type=Path, default=HERE.parent / "build/altirra")
    ap.add_argument("--timeout", type=float, default=90)
    ap.add_argument("--keep", action="store_true",
                    help="keep the private runtime/XDG work dir")
    ap.add_argument("--tz", help="POSIX TZ for the private FujiNet, e.g. EST5EDT")
    ap.add_argument("steps", nargs="*")
    args = ap.parse_args()
    if args.altirra is None:
        ap.error("pass --altirra or set ALTIRRA_SDL to the AltirraSDL source dir")

    sys.dont_write_bytecode = True
    sys.path.insert(0, str(args.altirra / "tests/ui"))
    from harness import AltirraTestHarness  # noqa: E402

    emulator = args.emulator or (args.altirra /
        "build/macos-release/src/AltirraSDL/AltirraSDL.app/Contents/MacOS/AltirraSDL")
    args.out.mkdir(parents=True, exist_ok=True)
    work = Path(tempfile.mkdtemp(prefix="parcel-altirra-"))
    runtime = work / "runtime"
    runtime.mkdir()
    shutil.copy2(args.runtime / "fujinet", runtime / "fujinet")
    shutil.copytree(args.runtime / "data", runtime / "data")
    (runtime / "SD").mkdir()
    shutil.copy2(args.runtime / "fnconfig.ini", runtime / "fnconfig.ini")
    if args.tz:
        ini = runtime / "fnconfig.ini"
        ini.write_text(ini.read_text().replace(
            "[General]\n", "[General]\ntimezone=%s\n" % args.tz, 1))

    os.environ.update({
        "XDG_CONFIG_HOME": str(work / "config"),
        "XDG_DATA_HOME": str(work / "data"),
        "XDG_CACHE_HOME": str(work / "cache"),
        "SDL_VIDEODRIVER": "dummy", "SDL_AUDIODRIVER": "dummy",
        "ALTIRRA_DISPLAY_BACKEND": "sdlrenderer",
    })
    log = (work / "emulator.log").open("wb")
    emu = AltirraTestHarness(executable=str(emulator), extra_args=["--ui-mode", "desktop", "--pacing=realtime"])
    ok = False
    try:
        emu.start()
        # The harness pipes the emulator's output; drain it so it never blocks.
        import threading
        for pipe in (emu._proc.stdout, emu._proc.stderr):
            threading.Thread(target=shutil.copyfileobj, args=(pipe, log), daemon=True).start()
        emu.close_dialog("SetupWizard")
        emu.pause()
        udp, web = free_port(socket.SOCK_DGRAM), free_port(socket.SOCK_STREAM)
        emu.send(f"fujinet runtime {web} {runtime / 'fujinet'}")
        emu.send(f"fujinet listen {udp} 0")
        emu.send("fujinet start")
        status = wait_status(emu, lambda s: s["running"] and s["connected"])
        print("FujiNet-PC up, web port", web, "state", status.get("stateDirectory"), flush=True)
        # Real time matters: FujiNet's network work runs on the wall clock while
        # the Atari's SIO timeouts run on emulated time.
        emu.send("set_speed normal")
        emu.send(f"fujinet run {args.image.resolve()}")
        emu.resume()

        for step in args.steps:
            kind, _, arg = step.partition(":")
            print("step", step, flush=True)
            if kind == "text":
                for ch in arg:
                    emu.send("send_text " + ch)
                    emu.wait_frames(4)
            elif kind == "key":
                emu.send("debugger_console e 02fc %02x" % ATARI_KEYS[arg])
                emu.wait_frames(6)
            elif kind == "clip":
                import urllib.request
                urllib.request.urlopen(urllib.request.Request(
                    f"http://127.0.0.1:{web}/clipboard", data=arg.encode(),
                    method="POST"), timeout=10).read()
            elif kind == "wait":
                time.sleep(float(arg))
            elif kind == "rate":
                a = emu.mem_read(0x12, 3); t = time.monotonic(); time.sleep(float(arg))
                b = emu.mem_read(0x12, 3); dt = time.monotonic() - t
                f = lambda x: x[0] << 16 | x[1] << 8 | x[2]
                print("speed", emu.send("get_speed"), "frames/s", (f(b) - f(a)) / dt)
            elif kind == "until":
                deadline = time.monotonic() + args.timeout
                while arg not in screen_text(emu):
                    if time.monotonic() > deadline:
                        print(screen_text(emu))
                        raise SystemExit("timed out waiting for %r" % arg)
                    time.sleep(.25)
            elif kind == "peek":
                print("peek $%s = $%02X" % (arg, emu.mem_read(int(arg, 16), 1)[0]), flush=True)
            elif kind == "reboot":
                emu.send(f"fujinet run {args.image.resolve()}")
            elif kind == "shot":
                emu.screenshot(str((args.out / (arg + ".png")).resolve()))
                text = screen_text(emu)
                (args.out / (arg + ".txt")).write_text(text + "\n")
                print("----- %s -----\n%s\n-----" % (arg, text), flush=True)
            else:
                raise SystemExit("unknown step " + step)
        ok = True
    finally:
        try:
            emu.send("fujinet stop")
            emu.send_raw("quit")
        except Exception:
            pass
        emu.stop()
        log.close()
        if ok and not args.keep:
            shutil.rmtree(work, ignore_errors=True)
        else:
            print("work dir kept:", work)


if __name__ == "__main__":
    main()
