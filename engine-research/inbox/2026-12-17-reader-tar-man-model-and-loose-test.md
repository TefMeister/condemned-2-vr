# The Mission 1 tar man's model, and a one-run loose-file test (C2-007) (reader, 2026-12-17, round 3)

Static only. Scratch: `D:/condemned-2-read/` (the player's own data; never for GitHub).
**Supersedes** one line of `2026-12-17-reader-arch02-archives-and-models.md` §4 ("upstream's whole full extract
relies on the game reading loose files"): see §3 below.

## 1. What a Mission 1 tar man wears `[measured]`
- The level database `worlds\sp\mission_01\m01.gamedb` refers to the model template record **`M01_OilMan`** 35 times
  (the CAI objects' model template; that these are the `Wave_Tarman_*` / `TarManW_*` / `MUTarSighting_*` objects
  is `[inferred]`: the object names are not stored as text there, and `M01_OilMan` is the only character model
  template next to the tar-man script lines).
- `M01_OilMan` in `database\yeti.gamedb` (read with the 2026-10-15 gamedb tools plus a record dumper,
  `D:/condemned-2-read/py/gdb_rec.py`): `ModelFile = models\chars\ai\m01\oilman\m01_oilman.mdl`,
  `AnimationTree = AI_Tarman, AI_Type01, AI_Type01Recoils`, `GibFX = Oilman_Gib_Explode1`,
  `DefaultWeaponSocket = R_Hand_Physics`, `RequiredWeaponSocket = LeftHand, LeftFoot`, `TorsoSocket =
  Torso_Forward`, `FacialAnimationTree = Face_Generic` (the AI behaviour record is `Oilman`, goal set `TarMan`).
- `m01_oilman.mdl` (a loose archive entry) -> `Models\Chars\ai\M01\Oilman\M01_Oilman.mesh`, anims from
  `models\chars\ai\global\anim\aibase_anyweap.mdl`.
- **Where the pieces are** (scanned the name tables of all 65 Mission 1 bundles):
  - `worlds\sp\mission_01\m01_0050.bndl` (6.1 MB, 23 resources): **`m01_oilman.mesh` (936,216 B),
    `m01_oilman.anim`, `oilman_head_{d,n,s}.tex`, `oilman_hair_{d,n,s}.tex`**, plus tar wall textures.
  - `m01_0000.bndl`: `oilman_torso_{d,n,s}.tex`, `oilman_legs_{d,n,s}.tex` (and the oilman gib meshes).
  - Others: `m01_0014` = Vanhorn tar version (`m01_vanhorn_tar.mesh`); `m01_0059` = tar victim props;
    `m01_0062` = vanhorn tar wall.

## 2. Prepared files (decompressed, in the form the archive's own entry unpacks to)
- **Unchanged:** `D:/condemned-2-read/loose-test/unchanged/game/worlds/sp/mission_01/m01_0050.bndl`
  (6,132,608 bytes = the archive's stated size; 94 chunks, 0 bad; `bndl.py roundtrip` identical;
  SHA-256 083b8b16df14b3aea6428d3f2bc63054005baf7c550fc666010b228ed891d430).
- **Marked (optional, to SEE whether the loose copy was used):** same path under `loose-test/marked/`. One
  resource changed: `oilman_head_d.tex` replaced by the bundle's own `wallplaster01a_d.tex` (identical
  52-byte header: same format and size). If the game reads it, the tar men's heads wear a plaster texture; the
  walls are not touched (their copy is unchanged). Nothing else differs.
- **The loose path** (`default.archcfg`'s `d:\Game` = the Assets `game\` folder; archive paths are relative to
  that root, as upstream's extractor writes them): **`Assets\game\worlds\sp\mission_01\m01_0050.bndl`**
  (i.e. `C:/NonSteam/condemned-2/app/Assets/game/worlds/sp/mission_01/m01_0050.bndl`; the `worlds\sp\mission_01`
  folders do not exist there yet). Take the whole `worlds` folder out afterwards.

## 3. Will the engine read it? Honest answer: unknown; the log can only half tell
- **Correction:** upstream does NOT rely on loose files winning over the archives. After its QuickBMS extract it
  **rewrites `default.archcfg` to the single line `d:\Game` and deletes `Layer01/Layer02.arch02`**
  (`FinishInstallation`, `src/ui/condemned2_launcher.cpp` ~l.509) `[measured]`. So "loose beats archive" is not
  proven by anyone.
- What our logs show `[measured: build-test-c2-home + build-local logs]`: `[NtCreateFile] FAILED:
  path='d:\Game\<resource>' -> 0xc000000f` only for resources that are **inside bundles and loaded on demand**
  (`.mdl` fx debris, `.gfx` menus, `.tex` icons; 107 gfx, 63 mdl, 52 tex probes); none of those is an archive
  entry. **No probe of any `.bndl`, `.wld` or `.gamedb` path appears in any log**: those are opened from the
  archive index without a loose look-up, or a loose tree is listed once at start (the mounting code is
  `sub_821B1998`, reads `d:\default.archcfg`, patterns `%s%s*.%s`, `Arch02`; not followed further)
  `[inferred]`. A successful open is not logged at all.
- So the run reads like this:
  - **Marked copy in place, tar man's head turns to plaster:** loose bundles override the archive. Big win (any
    bundle can be swapped loose).
  - **No change, and no new FAILED line for the path:** the loose bundle was ignored, as the log pattern
    suggests. Then the routes are: (a) loose single resources, which the engine DOES probe for
    on-demand loads (`d:\Game\models\chars\ai\oilman\mat\oilman_head_d.tex` would be the probe path if it is ever
    loaded on demand: not seen so far), or (b) upstream's way: full extract + `default.archcfg` = `d:\Game` +
    archives moved aside (only on a test copy; our own extractor can do it: `arch02.py raw` + `unlzx.exe`
    per entry, about 9 GB unpacked).
  - **The game crashes or the level fails to load:** the loose copy was read but is unacceptable (unlikely for
    the byte-identical unchanged copy; it would point at an expected stored/packed form).
- Order I would use: the unchanged copy first (proves it loads at all), then the marked copy (proves it is
  read). Same save, Mission 1, a spot with tar men (their heads are in this bundle; torso and legs come from
  `m01_0000`).
