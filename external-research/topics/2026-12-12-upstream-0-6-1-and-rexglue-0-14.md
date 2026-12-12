# Upstream 0.6.1, and ReXGlue v0.12 to v0.14 (a write folder for read-only game files)

**Status:** 🆕 new · **Priority:** low (no rebase is planned; for the day one is). Our build is upstream 0.1.0 plus
ours on The Darkness's SDK (v0.10.0 plus patches) `[board]`. All `[reported 2026-12-12, release notes]`.

## What changed

- **Condemned2Recomp 0.6.1 (2026-11-16)**, pushed early "due to the extensive changes in RexGlue-SDK": a new custom
  keyboard-and-mouse input driver; the forensic tool no longer blocks pickups; the use action no longer breaks after
  picking up or using alcohol bottles; a crash from a left-over menu hook fixed; native mouse-look sensitivity hooked,
  with separate sensitivities for aiming and tuning; missing audio fixed by putting `audio_maxqframes` back to its
  default; SDK 0.10.1. No commits since.
- **ReXGlue SDK v0.12.0 to v0.14.0** (11-28 to 12-09; the full list is in The Darkness's topic of the same date):
  - v0.14.0 adds `title.game_vfs_write_overlay`: for a game served from a package or disc image, the game's writes go
    to a separate host folder (or to a scratch folder emptied at exit), and `title.game_vfs_overlay` lays a host
    folder over `game:`, its files winning. `title.game_writable` is named as the switch for a folder game.
  - v0.13.0/v0.14.0: pad input while the window has no focus is `hid.background_input`; older setting names are
    retired (a value under an old name is ignored with a warning); Windows builds need Clang 22.
  - Picture fixes: unclipped-draw extents (v0.12.0), back-face stencil on D3D12 (v0.13.0), blend factors, constant
    alpha and clears (v0.14.0).

## Why it matters here

- **The "D:\Save access denied" line** (topic 2026-11-14): on a later SDK the refused write could be given somewhere
  to land instead (a write folder, or the folder-game switch), which would silence it; still harmless today because
  real saves go to the user-data folder `[inferred-static]`.
- **0.6.1's bottle and use-action fix** is a gameplay fault we would carry on 0.1.0; worth remembering if the use
  button stops working after a bottle in a headset run `[hypothesis: not seen yet]`.
- A rebase onto 0.6.1 needs psxrestore's SDK branch (topic 2026-11-07) and moves the save folder (topic 2026-11-14).

## Sources

- psxrestore and the Condemned2Recomp contributors, release 0.6.1 — https://github.com/psxrestore/Condemned2Recomp/releases
- ReXGlue SDK developers, releases v0.12.0 to v0.14.0 — https://github.com/rexglue/rexglue-sdk/releases
