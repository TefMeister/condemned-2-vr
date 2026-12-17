# Weapons by command (C2-004): how upstream does it, and the same calls in OUR build

From: the static reader of the 2026-12-17 live session (nothing launched, nothing deployed).
Upstream read from a read-only clone of psxrestore/Condemned2Recomp (tags 0.4.0, 0.5.1, 0.6.1).

## 1. Upstream's mechanism (both cheats are the same call)

- **Weapon Spawner (0.4.0)** and **Starting Weapon (0.5.1+)** both send the game's own level-script command
  `msg Player (ACQUIREWEAPON <record>)` and then `msg Player (ACQUIREAMMO <record>)` through the game's
  `CCommandMgr`. No inventory code of their own `[measured: src/condemned2_cheats.cpp at 0.4.0 and 0.6.1]`.
- The call is `CCommandMgr_Process(mgr, cmd, 0, 0, 0)` (their `REX_IMPORT(... bool(u32,u32,u32,u32,u32))`), where
  `mgr = *(u32*)kCCommandMgr`, and the command string is copied into a guest heap block they allocate once
  (`SystemHeapAlloc(0x1000)`) `[measured: src/condemned2_hooks.cpp 0.4.0]`.
- **Thread:** queued, then run inside their hook of `UpdateFrame` (a per-frame engine function) BEFORE the original
  runs, i.e. on the game's main thread at a frame boundary `[measured]`. Never called from a UI thread.
- Same route for other cheats: God mode = `msg Player (candamage 0|1)`; `msg Player (GRENADEOVERRIDE Taser_Level03)`;
  `msg Player (flashlightintensity <n> 1)` `[measured: 0.6.1 cheats.cpp]`.
- **Why 0.5.1 dropped the free spawner:** weapon models/anims live in LEVEL bundles (`.bndl`). Giving a weapon whose
  bundle is not loaded caused "asset interference" (release note `[reported]`). 0.5.1+ gives the weapon only at
  level start (hook of `DefaultWeapon`, TU 0x826A26D8) after loading the weapon's bundle through the resource
  manager: `engine=*(0x82932814)`, `rm = engine->vtbl[0x14](engine)`, `handle = rm->vtbl[0x68](rm, "Worlds\\SP\\Mission_0N\\M0N_0000.bndl")`,
  released with TU 0x821B1010 at the next level load `[measured: src/condemned2_assets.cpp 0.6.1]`. The weapon ->
  bundle table (47 entries) is in that file.

## 2. CAUTION: upstream's addresses are for the TITLE-UPDATE xex, not ours

Upstream since 0.3.1 recompiles the title-updated `default.xex` (their config is literally "Title Update
Version"; `$systemupdate/su20076000_00000000` in our Assets folder is that TU). We compiled the base disc xex.
None of their named addresses match our image except by accident (`sub_82505008` exists in ours but is a different,
70-line function) `[measured: funcidx.json lookups]`.

## 3. The same pieces found in OUR base image (default.bin / generated/)

| piece | upstream (TU) | ours (base) | how found |
|---|---|---|---|
| `CCommandMgr::Process(this, const char* cmd, HOBJECT sender, HOBJECT activator, u8 flag)` | 0x82505008 | **`sub_82505190`** | 48 callers; prologue keeps r3 this, r4 text (null/empty check), r5, r6, r7 byte stored at +77 of a new command `[measured asm]`; role `[inferred-static]` |
| global `g_pCommandMgr` | 0x8294F74C | **0x8294F65C** | callers `sub_8244B2F8`, `sub_824779A0` load r3 from it right before `bl 0x82505190` `[measured asm]` |
| `IsValidCmd` | n/a | `sub_824FBCD0` | references "Command is empty!", "ERROR! - IsValidCmd()" `[measured]` |
| `MSG` command entry (`s_ValidCmds[0]`) | n/a | table at 0x828FDA70, filled at runtime by `sub_828902A0`: min/max args 2/2, precheck `sub_824FF360`, process `sub_824FD910` -> `sub_824FC258` (the object-message sender) `[measured]` |
| ACQUIREWEAPON pre-check | n/a | `sub_824A2C50` ("MSG - ACQUIREWEAPON - No weapon specified!" / "Invalid weapon '%s'!"), looks the name up via `sub_826C3708` on `*(0x82967040)` (weapon DB category) `[measured asm; meaning inferred]` |
| player message names table | n/a | static init `sub_82889E18` (ACQUIREWEAPON, ACQUIREAMMO, ACQUIREGEAR, ACQUIREMOD, RESETINVENTORY, GRENADEOVERRIDE, FORCESPECIALMOVE, FACEOBJECT, MISSIONFAILED...) `[measured strings + xref]` |
| per-frame game-thread spot | UpdateFrame 0x82123048 | we already hook FlipScreen `sub_82122EA8` and run the bridge's `BRIDGE_CMD_ON_FRAME` jobs there (`C2HandsOnFlip`) | `[measured: our src]`; that it is the same thread the server shell runs on is `[inferred-static]` (single-player LithTech runs client and server in one loop) |

## 4. A test needing NO new code (the bridge is already in b004, `C2_BRIDGE=1`)

In a level, with the bridge up:
1. `gstr "msg Player (ACQUIREWEAPON Shotgun_Pump)"` -> answers guest address A (bridge.c tokenizer keeps quoted spaces)
2. `gmem 8294F65C 4` -> M (must be non-zero in a level)
3. `gcall 82505190 M A 0 0 0` -> r3 = 1 expected
4. then the same with `ACQUIREAMMO Shotgun_Pump`.
Pick a weapon whose bundle is ALREADY loaded in that level (e.g. `Handgun_38`, `Shotgun_Pump`, `Pipe`, `Brick`,
`Crowbar` are Mission_01 per upstream's table) to avoid the asset trouble. `gstr` reuses one string slot, so do
one command per gstr/gcall pair. Prediction: weapon appears in hand / inventory; an unknown name prints the
"Invalid weapon" warning (debug output only) and does nothing. `[hypothesis until run]`
For a C2-004 build: queue strings, run `sub_82505190(*(0x8294F65C), str, 0, 0, 0)` from the FlipScreen hook.
Loading another level's bundle needs the base-image equivalents of upstream's engine pointer and resource-manager
vtable slots (TU 0x82932814, +0x14, +0x68, release 0x821B1010); NOT yet located in ours `[open]`.

## 5. Weapon record names
Upstream's list "found in yeti.gamedb" (0.6.1) `[reported]`:
Melee: Baseball_Bat, Baton, BattleAxe, BattleAxe_2H, Brace, Brick, Bowling_Ball, Broadsword, Cleaver, Crowbar,
Crutch, FireAxe, fire_poker, Flashlight, Frying_Pan, Golf_Club, Large_Wrench, Meat_Hook, Paper_Cutter, Pipe,
Pipe_Lever, Pipe_Steam, Prosthetic_Arm, Rebar_Bent, Rebar_Straight, Rip_Hammer, Saw_Lollypop, Short_Sword, Shovel,
Skull, Sledgehammer, taxidermy_knife, Tire_Iron, War_Hammer.
Pistols: Handgun_22, Handgun_38, Handgun_44, Handgun_9mm. Shotguns: Shotgun_Double, Shotgun_Pump, Shotgun_Riot.
Rifles/SMG: Rifle_Assault, Rifle_Lever, Subgun_Street. Special: Special_Crossbow, Special_Crossbow_NoExplode.
Grenade-slot: Taser_Level03 (via GRENADEOVERRIDE). Verifying against the database itself: see the archive file
(2026-12-17-reader-arch02-archives-and-models.md) if it got that far.

## 6. Console variables / cheat strings in default.xex
No "god", "give", "GiveWeapon", "cheat" console command in the image `[measured: byte search]`. Present: `FPSMode`
(0x82028934, used by `sub_8241C3C0`; upstream sets it as a console int: "unlimited ammo + starting firearm"),
`SkipIngameMovies`, `CheatHealth`/`Cheats` (0x820171D0 / 0x82017440, game-rules strings), `CANDAMAGE` message.
So `"FPSMode" "1"` in autoexec.cfg is a zero-code thing to try `[hypothesis: upstream sets it through SetIntCvar,
our autoexec route sets console vars the same way]`.

## 7. Two-handed information per weapon
- Weapon DB attributes in the image: `LeftHandWeapon` / `RightHandWeapon` (0x820211C4 / 0x820211D4; read by
  `sub_823B2E28`, `sub_823F8E58`, `sub_824E7D88` and others), plus `HHModel`, `HHModelAttached`, `HHMaterial`,
  `HHModelScale`, `ComplimentaryWeapon`, `HiddenPiece`, `FireAlongMuzzleSocket`, `PVMuzzleFX` `[measured strings]`.
  In FEAR-family games these are per-HAND structs (which model each hand holds), not an off-hand grip point
  `[inferred from the FEAR SDK pattern]`.
- The off-hand grip itself is an animation model key: `IK ON <chain> SyncTarget|Weapon <socket>` parsed by
  `sub_82396D30` (strings `SyncTarget`, `ON` at 0x8201F90C) — see `modding-notes/2026-11-12c`. The socket names
  are in the weapon models/animations (archive), not the xex. Hand node names in the image: `RightHand`,
  `LeftHand` (0x82014D0C/18), `BODY_LeftArm`.
