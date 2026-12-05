# Developing parcel

The UI is plain conio text. `src/` is portable; machine-specific code lives in
`src/<platform>/`. `mekkogx/` is vendored from upstream MekkoGX and isn't
edited.

## Building

    make atari        # -> r2r/atari/parcel.atr (bootable), parcel.com
    make apple2       # -> r2r/apple2/parcel.po (ProDOS, boots parcel)

Needs cc65, plus `dir2atr` and `atr` for the Atari or AppleCommander (`ac`,
`acx`) for the Apple II. fujinet-lib is pinned to 5.1.1 and fetched
automatically. The HTML parser needs current FujiNet firmware (master,
late 2026).

## How it works

Tracking data comes from [PackageRadar](https://packageradar.com), which renders
a carrier's full event history server-side:

    https://packageradar.com/courier/<slug>/tracking/<number>

The FujiNet fetches that page and parses it with its **HTML parser**
(`network_set_parser(PARSER_HTML)`: Gumbo plus CSS selectors). The computer
only sends selectors and receives short ASCII strings back, so it never holds
the ~31 KB page.

| Field | Selector |
| --- | --- |
| page is valid | `h1 strong` (missing on the site's 404 page) |
| not fetched yet | `#tracking-waiting` (first visit; no events) |
| courier | `.by-courier a` |
| service, from, to | `.extra dt` / `.extra dd` (repeat) |
| event *n* | `ul.checkpoints > li:nth-child(n) i@class`, `... time@datetime`, `... strong`, `... em` |

Each event's icon class (`icon delivered`, `icon delivery-fail`, ...) is one of
the categories on the site's per-courier status page
(`/courier/<slug>/status`: each heading links to `/status/<class>`).
`src/status.c` maps it to an English label. That label is the event's status
line, and the newest event's label is the package status shown in reverse
video. The site's own `<strong>` text is mostly that same heading, but a few
categories (delay, re-routed, duties paid) come back in Russian. Unknown
classes and `other` keep the site's text.

Repeating the same selector returns the next match. Any other selector starts
over from the first match. That's why events are fetched by index
(`nth-child`), which keeps each event's fields together even if one is missing.
The firmware doesn't trim the text it returns, so `fh_query()` collapses
whitespace as it reads.

Other sites that were tried and don't work: AfterShip, ParcelMonitor and
PackageTrackr return 403 (Cloudflare). DHL's own site and `utapi` block
scripted tracking. 17track, TrackingMore, Ship24 and ParcelsApp fill in results
with JavaScript. PackageRadar also needs a login for carrier auto-detection,
which is why the app asks for the carrier.

### Time zones

PackageRadar gives every time in Moscow time (+03:00), not the facility's
local time. parcel asks the FujiNet clock for its current UTC offset
(`clock_get_time(..., TZ_ISO_STRING)`) and converts each event into that zone.
The zone is shown on the separator line, e.g. `UTC-5`. The current offset is
used for every event, so an event on the other side of a DST change is off by
an hour. If the clock call fails, times are shown as the site gives them.

`test/altirra_run.py --tz <POSIX TZ>` sets the private FujiNet's zone.

### Saved packages

Saved packages live on the FujiNet as app keys (creator `0x4E42`, app `0xAC`),
not on the disk: key 0 holds the count, keys 1-8 hold `slug TAB number TAB label`.

### Clipboard

CTRL+V at the tracking-number prompt reads the first line of
`N2:CLIPBOARD:///`. ESC while loading is checked between events; the first
page request can't be interrupted.

## Detail screen

The detail screen opens with two reverse-video bars: carrier and service,
then tracking number and saved label. Below them is the current status, after
a corner (`└`). A blank line, the page line (events shown, time zone) and
another blank line come next. Then come the events: the place, the time flush
right, and the status underneath with the same corner. The header appears as
soon as the first event is read, and the rest of the events follow. Sender and
recipient locations and dimensions are never shown.

## Apple II

The Apple II build has no carrier logos: the detail header is two
reverse-video rows, as for a carrier without one on the Atari. Its home-screen
box is just the front face, in MouseText on an enhanced //e or later and in
plain characters on older machines (which also show everything in upper case).

## Atari carrier logos

On the Atari the detail header carries the carrier's logo. Rows 0-1 take
the carrier's background colour, and the logo sits in columns 0-7. Carriers
without a logo (Australia Post, PostNL, TNT, Aramex, Cainiao, Japan Post,
OnTrac) keep the plain reverse-video bars.

A logo is 32x16 pixels, and a pixel is one colour clock (two GRAPHICS 0 dots)
by one scanline: the resolution of a player. Three layers draw it:

- A display-list interrupt (`src/atari/logo_dli.s`) sets COLPF2/COLPF1 for
  the two header rows only. The header text uses the same colours.
- Redefined characters in a RAM copy of the font draw the foreground
  pixels. In GRAPHICS 0 these can only be the background's hue at
  another luminance, e.g. black on white.
- Up to four players (8 pixels wide) and four missiles (2 wide, in their
  player's colour) add every other colour.

The art is plain text in `logos/<name>.txt`:

    slugs: dhl dhl-global-mail dhl-pl
    bg: $2C        # header background, Atari colour
    fg: $20        # header text and '#' pixels (only the luminance shows)
    R: $44         # any other character: a sprite colour
    art:
    <16 lines of 32 characters: '.' background, '#' foreground, R ...>

`python3 tools/mklogos.py` turns them into `src/atari/logo_data.c`. It
assigns the sprites, rebuilds every pixel from the result to check it, and
fails with each colour's columns when a logo needs more than four players.
Colours were picked from Altirra's NTSC palette: hue 4 is red, 2 and F are
gold/yellow, 1 is yellow-green.

`make logo-demo` builds a disk that steps through every carrier's detail
screen with made-up events (ESC for the next one) and makes no network
requests. A plain `make atari` afterwards is the normal build again.

## Testing

`test/harness/` compiles the firmware's own HTML parser and ASCII sanitizer
into a host tool and runs the app's selectors against saved pages in
`test/fixtures/`:

    cd test/harness && make check

It expects a fujinet-firmware checkout next to this repo; override with
`make check FIRMWARE=<path>`.

`test/altirra_run.py` boots the disk in a headless AltirraSDL connected to a
private copy of an ATARI FujiNet-PC build, types input, and saves the screen
as text and PNG:

    python3 test/altirra_run.py --runtime ../fujinet-firmware/build/dist \
        --altirra <AltirraSDL source dir> \
        until:TRACKER text:T text:2363244984 key:return key:return \
        until:ESC=Back wait:2 shot:dhl

`--altirra` can also come from `$ALTIRRA_SDL`. Things that matter for that
script:

- **`--pacing=realtime`** is required. A headless AltirraSDL otherwise runs
  unthrottled (~23x). FujiNet's ~1 s HTTP fetch then outlasts the Atari's SIO
  timeout, which is counted in emulated time. The firmware completes PARSE but
  the Atari has already retried, and the retry fails with error 144.
- The harness's `key` command only reaches the ImGui UI. Return, Esc and the
  arrow keys are posted as key codes to `CH` ($02FC) through the debugger.
  Printable characters go through `send_text`.
- While it runs, the headless emulator shows a bouncing Dock icon on macOS.

## Known issue: wrong carrier → error 144

For a number under the wrong carrier, the site sends a *relative* redirect
(`/detect/<number>?courier=...`). The firmware's `mgHttpClient::_perform_redirect()`
uses `Location` as the new URL without resolving it against the current one,
so the request fails with "Failed to resolve". The app shows "Request failed …
Check the number and carrier." A firmware fix that resolves relative redirects
would turn this into the intended "Not found".
