# Archives and models (C2-007, the tar monster's look): format, tools, where the tar models are

From: the static reader of the 2026-12-17 live session. Nothing launched; nothing written in the game folder.
Scratch output (the player's own data, never for GitHub): `D:/condemned-2-read/` (TOC listings, packed raw
entries, decompressed files in `x/`). Tools written: `dev-archive/tools/arch02.py`, `dev-archive/tools/bndl.py`
(no game content). Decompressor built in `D:/condemned-2-build/staging-reader/` (`unlzx.exe`, the 2026-10-15
`unlzx.c` from `staging/condemned-2-vr/world-unit-2026-10-15/` linked with the SDK's libmspack `lzxd.c`).

## 1. The .Arch02 archive `[measured 2026-12-17]`
- `RATL` = the PC "LTAR" archive (FEAR's .Arch00) written big-endian, version 3. Header 0x30: magic, version,
  names_size, dir_count, file_count, 3 x u32, 16-byte hash. Names at 0x30. Files: 32 bytes each =
  name_off u32, data_off u64, zsize u64, size u64, compression u32 (9 = packed). Dirs: 16 bytes = name_off,
  first_subdir, next_sibling, file_count; files are listed in dir order.
- Layer01: 482 dirs, 1,255 files (589 .mdl, 579 .bndl = 7.6 GB unpacked, 28 .gamedb, 26 levels' .wld/.wldsrvr/
  .wldclnt/.lvbndl, shaders, sound). Layer02: 91 files (the multiplayer/"fc" levels).
- Packed data: chunks of `u32 BE length` (`0xF000xxxx` = stored as is), each XMem LZX for 64 KiB of output,
  window 2^17. Decompress: `arch02.py raw <arch> <regex> <dir>` then `unlzx.exe <raw> <out> <size>`.
  Measured: every small file decoded cleanly; `m01_0000.bndl` had 1 bad chunk of 1,457 (libmspack rc 11 at
  packed offset 25,643,116; 2 well-formed XMem frames, so a decoder corner case, not bad data `[inferred]`);
  m01_0001..0004, m05_0000 and the gamedbs decoded with 0 bad chunks.
- Prior art: upstream's launcher (0.3.1+) runs **QuickBMS + `condemned2.bms` 0.2.1a**
  (psxrestore/QuickBMS-For-Recomps 0.12.0) to unpack both archives LOOSE into `Assets/game/` "for best
  performance and modding" `[reported + measured script]`. I downloaded that zip (SHA-256 matches upstream's
  pin b9d4f9ef...) to `D:/condemned-2-read/quickbms/`; **running it was refused by the permission system**, so
  everything above uses our own decoder instead. It is still the off-the-shelf full-extract route if Tefa
  approves running it.
- JSR package `@gmvjs/lithtech` (MIT) reads LTAR .arch00/.arch01, `.mdl` + `.mesh` models, `.tex`, `.anim`,
  `.wld` for F.E.A.R. Online (also Jupiter EX) `[reported, not tried]`; ours are the same file kinds
  byte-swapped (`.mdl` magic `LDOM` = MODL, meshes `HSEM` = MESH, anims `MINA` = ANIM), so it is the nearest
  model/texture reader to port `[inferred]`. No Condemned 2 model tool was found on the web.

## 2. Inside: level bundles hold the meshes and textures `[measured]`
- `.mdl` (in the archive as loose entries, ~8-25 KB) = skeleton + sockets + anim links + the mesh path; e.g.
  `models\chars\ai\agent_tar\agent_tar.mdl` -> `Models\Chars\ai\Agent_Tar\Agent_Tar.mesh`, bones Pelvis..
  L_Hand/R_Hand, anims from `models\chars\ai\global\anim\ai_global.mdl`.
- The `.mesh`/`.tex`/`.anim` live inside level bundles `.bndl`: `LDNB` (BNDL swapped), u32 3, u32 names_size,
  0, 0, u32 count, the names, then `count` x (u32 name_offset, u32 size, data) with NO padding.
  **`bndl.py roundtrip` on m01_0000.bndl (810 resources, 95 MB) wrote it back byte-identical.**
  `bndl.py swap` replaces one resource. `.tex` = 52-byte header (u32 3 first) + Xbox 360 GPU data (sizes like
  65588 = 52 + 64 KiB: block-compressed and very likely TILED; untile/retile needed for edits `[inferred]`).
- `.lvbndl` (`SRVL`) = the level's resource manifest (which meshes a level uses).

## 3. The tar monster: names found
- Level script of Mission 1 (`worlds\sp\mission_01\m01.gamedb`) spawns them by template name:
  `msg System (spawn Wave_Tarman_CAI01..04)`, `spawn Med_tarman01/02`, `LMFA_Tarman_CAI02`, `TarManW_CAI_01..04`,
  `TarManDog_CAI_01`, sync action `Berserk_Tarman`, anims `Tarman_Idle_Fist_Crouch`, `Tarman_Ent_ThroughFloor`
  `[measured strings]`. The objects are in `m01.wldsrvr` (`Wave_Tarman_CAI01`, `WaveR_Tarman_CAI01..06`, ...).
- Model files (archive .mdl): `models\chars\ai\oilman\oilman.mdl`, `oilman_ceiling`, `m01\oilman`, `m05\oilman`,
  `m05\oilman_ceiling`, `m09\oilman`, `agent_tar`, `m05\agent_tar`, `tar_victim`, `vanhorn_tar`,
  `m01\vanhorn_tar`; props `models\props\m01\tar_victim\*` (poses), `tar_pod`, `tar_deco`, `vanhorn_tar_wall`.
- Where the pieces are: `m01_0000.bndl` has `models\chars\ai\oilman\mat\oilman_{torso,legs}_{d,n,s}.tex`,
  `models\chars\ai\tar_victim\tar_victim.mesh`+`.anim`, the oilman gib meshes; `m05_0000.bndl` has
  `models\chars\ai\m05\oilman\m05_oilman.mesh` and `oilman_head_*.tex`. Mission 1's manifest lists
  `Tar_Victim.mesh` and `M01_Vanhorn_Tar.mesh` but no Oilman mesh, so WHICH model a Mission 1 "Tarman" wears
  is still open: it is on the AI's database record (character -> model), not read yet `[open]`.

## 4. Round trip: feasible? Which tool?
- Container level: yes. Archive TOC and bundle layout are fully parsed; bundle rebuild is byte-identical; the
  archive allows STORED chunks (`0xF0000000` flag in the reader code), so a repacked archive needs no LZX
  compressor `[inferred]`.
- Safer than repacking: the archive search order. `default.archcfg` lists `d:\Game` BEFORE `Layer02`/`Layer01`,
  the Assets `game\` folder already holds loose files the game uses (menu movies), and upstream's whole
  "full extract" relies on the game reading loose `game\...` files. So a loose `game\worlds\sp\mission_01\
  m01_0000.bndl` (or a loose `.mdl`) should override the archive copy `[inferred; needs one run to prove]`.
- Proposed first proof (needs a game run, not done): copy `m01_0000.bndl` loose UNCHANGED -> Mission 1 loads;
  then swap one oilman `.tex` for another of the same size and format -> visible change. Edits to meshes need a
  Jupiter EX mesh reader/writer (port from `@gmvjs/lithtech` or write our own); textures need Xbox 360
  untile + DXT. Our tools: `arch02.py` (list/raw/get), `unlzx.exe`, `bndl.py` (list/get/roundtrip/swap).
- Note: 0.1.0 (our base) vs TU: upstream patches the archives? No: the TU replaces `default.xex` only
  `[inferred from their launcher: TU step then BMS extract of the same Layer files]`.
