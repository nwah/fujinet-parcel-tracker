# Parcel Tracker

A package tracker for 8-bit computers with a [FujiNet](https://fujinet.online).

|         | Saved packages | Tracking |
|---------|----------------|----------|
| Atari    | ![Atari home screen](docs/atari-home.png) | ![Atari tracking screen](docs/atari-tracker.png) |
| Apple II | ![Apple II home screen](docs/apple2-home.png) | ![Apple II tracking screen](docs/apple2-tracker.png) |

## How it works

Tracking data comes from [PackageRadar](https://packageradar.com). The FujiNet
fetches the tracking page and reads the information out of it with its
built-in HTML parser, so the computer only ever receives the short pieces of
text it shows.

## Requirements

- An Atari 8-bit or an Apple II with a FujiNet.
- Current FujiNet firmware (master, late 2026); older firmware has no HTML
  parser.

## Using it

- **A** Add: tracking number, then the carrier from a list (**Other** lets you
  type a PackageRadar slug), then an optional label. The package is saved and
  tracked.
- **T** Quick track: the same, without saving. Press **S** on the results to save.
- At the tracking-number prompt, **CTRL+V** pastes the first line of the
  FujiNet clipboard, which you fill from the FujiNet web UI.
- **RETURN** tracks the selected saved package. **D** deletes it.
- While a package loads, **ESC** stops reading and goes back.
- Results: up/down scroll one event, left/right one page, **R** refreshes,
  **ESC** goes back.

Saved packages are stored on the FujiNet, not on the disk, so they follow the
FujiNet rather than the disk image.

Event times are shown in the FujiNet's time zone, which is set in the FujiNet
web UI (a POSIX TZ string such as `EST5EDT,M3.2.0,M11.1.0`; the default is
UTC). The zone is shown on the line above the events.

On the Atari, the tracking screen shows the carrier's logo. The Apple II
version has no logos.

## Known issue

A tracking number entered under the wrong carrier shows "Request failed …
Check the number and carrier." rather than "Not found". This needs a FujiNet
firmware fix; see [DEVELOPING.md](DEVELOPING.md#known-issue-wrong-carrier--error-144).

## Building and development

See [DEVELOPING.md](DEVELOPING.md).
