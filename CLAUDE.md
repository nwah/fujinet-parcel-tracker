# parcel

The global rules apply here. Explore with Semble, delegate substantial C to a
Sonnet subagent, and verify firmware behaviour rather than assuming it. This file
records only what a subagent needs to know about this codebase.

## Conventions

C for cc65, C89-style: declarations at the top of a block, `/* */` comments
only. `src/` is portable conio code; anything machine-specific goes in
`src/<platform>/`. `mekkogx/` is vendored verbatim from upstream MekkoGX and is
never edited.

## Verifying

- Selector questions: `cd test/harness && make check` (the firmware's own
  parser, against `test/fixtures/`). Add a fixture before changing a selector.
- On-device behaviour: `test/altirra_run.py` (see DEVELOPING.md). Never point tests at
  the user's running FujiNet-PC or NetSIO hub. The script uses a private copy
  and private XDG dirs. Don't launch AltirraSDL without `--test-mode`/isolated
  XDG: it loads the user's settings and attaches to their hub.

## Logos

Edit `logos/*.txt`, then run `python3 tools/mklogos.py`; never edit
`src/atari/logo_data.c`. Test them with `make logo-demo` in
`test/altirra_run.py`, not against the live site: the demo makes no
PackageRadar requests.
