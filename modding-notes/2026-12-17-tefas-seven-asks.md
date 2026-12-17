# Tefa's seven asks: HUD panel, weapons by command, the wheel, two hands, EVP, enemies, the tar man (2026-12-17, /lm, Opus)

Tefa, 2026-12-17 ~18:35: *"next up is Condemned 2, can you bring EVP to it, use commands to bring up weapons and see if
guns can be two handed, if a weapon wheel can be implemented adn please look if you can change the look of a tar monster
by extracting it, changing something in blender and putting it back in the game, also if enemies can be added to the
game. hud needs to be on the flat screen stuck to my face and made as big as you did with the darkness"*.

Everything below ran on the pretend headset (OpenXR Simulator + VR Bench's pinned controllers), test copy
`C:/NonSteam/condemned-2/build-test-c2-home`, Mission 1's opening room from the existing checkpoint. Nothing worn.
Installed as **b005** (`Seven asks 2026-12-17/v0.1.0-b005`, exe `4ef8c430ccb2`, today's SDK DLLs). The save was never
written (checkpoint still dated 2026-10-25; every run left by "Quit to Main Menu" without saving, or by the Quit line).

## C2-009 the HUD on a head-stuck panel, as big as The Darkness's

- `vr_hud.cpp` = The Darkness's SDK patch 18 half (`dk_draw_ndc`), fixed to the view (no anchor, no hop): every draw
  after the frame's final composite is the UI (Scaleform: the HUD and the pause menu), shrunk to a centred 16:9 panel,
  `hud.w` 0.55 half-width as a tangent = about 58 degrees wide, centred on straight ahead (the off-centre view's
  tangents from `dk_xr_eye_fov`), `hud.pitch` 0.
- **Condemned 2's marker draws** (found with `hudd.seq`, a new frame-order recorder): the composite is vs
  `8F001CD1AB0C27DB` / ps `D8C025A70AB454DA` then the marker vs `7EE491A34FEB0A4C` / ps `00B1C13BD8B24C88`; the UI follows
  `[verified-live 2026-12-17, n=5 runs]`.
- **Trap: the frame is drawn in TWO tiles** (Xbox 360 predicated tiling): composite + UI come once per tile, each with
  its own screen mapping. The first try drew the panel twice and blacked half the world. Fix: the HUD ends at the
  next tile's composite (`hud.stop`), and the panel maths goes through the marker's own NDC map (a full-screen quad:
  tile x = screen x * S1 + O1). Then one panel per eye, world untouched.
- Measured: panel 45 % of the eye's width at the simulator's tangent 1.2349 (0.55 / 1.2349 = 44.5 %), centred
  `[measured 2026-12-17]`. The health bar (Y = check brought it up) sits in the panel's top-left corner; the pause
  menu is the same panel. The main menu has no marker and stays full size.
- Seen: a thin white bar along the panel's lower edge on the pause menu (part of the menu art or a tile seam, not looked
  into).

## C2-004 weapons by command

- The game's own level-script command manager: `CCommandMgr::Process` = `sub_82505190(*(0x8294F65C), text, 0, 0, 0)`
  (the reader's find; upstream 0.4.0's Weapon Spawner sends the same lines). Proven live by `msg Player
  (flashlightintensity 0.1 1)` dimming the light at once.
- **`ACQUIREWEAPON` alone did nothing**: Condemned 2 carries ONE weapon and refuses a new one silently while the slot
  is full. `msg Player (RESETINVENTORY)` first, then `ACQUIREWEAPON Handgun_38` + `ACQUIREAMMO`: the revolver in the
  right hand `[verified-live 2026-12-17, n=3 weapons: Handgun_38, Brick, Shotgun_Pump]`.
- Bridge: `give <record>` (empties the slot first; `give <record> keep` does not), `gcmd <any script line>`, `world`.
- Only weapons whose models the level ships work safely (upstream dropped its free spawner over "asset interference");
  the reader's table of all 26 level manifests is in `engine-research/inbox/2026-12-17-reader-acquireweapon-and-current-weapon.md`.
  Loading another mission's bundle (engine `*(0x82932814)`, resource manager vtable +0x14, load +0x68, release +0x6C)
  is located statically, not used.
- Not built yet: everything from the start of a level without a command (the launcher route, Lanes §28).

## C2-006 the weapon wheel

- `vr_wheel.cpp` + The Darkness's pure `vr_wheel_logic.cpp` / `vr_wheel_draw.cpp` + SDK patch 19's overlay. **B held
  0.25 s** opens it in the room 0.45 m ahead; the right controller points; letting go gives the lit weapon at the next
  frame end (RESETINVENTORY, ACQUIREWEAPON, ACQUIREAMMO). A short B is handed on as before (reload).
- The slices are the current level's weapons only (world name, read at frame end: `worlds\sp\mission_01\m01.wld`).
- `[verified-live 2026-12-17, simulator]`: opened with 8 Mission 1 slices (Handgun 38, Shotgun Pump, Pipe, Brick,
  Crowbar, Brace, Crutch, Prosthetic Arm), the pinned right hand lit Brick and letting go gave it; with
  `wheel.force_lit 1` the picture in the pretend headset showed the wheel with Shotgun Pump lit gold, and the shotgun
  was given. A short B's reload was not looked at.

## C2-005 two-handed guns: yes, the game has its own

- **Every two-handed gun's animation sends `IK ON LeftArm Weapon IK_Attach`**, and those gun models have an
  `IK_Attach` socket (shotgun_pump, assault_rifle, rifle_lever, combat_shotgun, doublebarrel, subgun; not the revolver
  or the 9 mm) `[seen live for Shotgun_Pump; the rest measured in the model files by the reader]`. b004's hands held
  both IK slots, so the game's key found none free: the left hand never went to the gun.
- b005: when that key comes, our LeftArm slot is handed to the game, which sets it up on the gun's `IK_Attach`
  (`hands.two_keys` 1, `hands.game_left` set, the game's set-up logged). **LG held** = the left hand back on its
  controller (`hands.lg_frees` 465 in one 5 s hold). When the game lets go (IK OFF / another weapon), our chain comes
  back by itself. `hands.two 0` = the old way.
- **Not yet seen with eyes**: the gun points down-left in the pictures because the hand's TURN still does not follow
  the controller (the open FLAT row, `MODEL: FABLE`), so the left hand on the pump sits out of view. Until the right
  hand turns with the controller, two-handed aiming cannot be judged.
- ⚠️ **Clash**: LG is also the game's run (LB) on Condemned 2's Quest map: holding it to let go of the gun also runs.
  A question for Tefa.
- A possible duplicate: each hand-over re-runs the chain set-up on the same slot, which registers its node callbacks
  again (they act on the same chain, so it is the same solve twice). Watch for slowdown after many weapon switches.

## C2-003 Enhanced VR Presence, first step

- The app knows Condemned 2 by its program (`Link.cs` `GameKind.Condemned2`, data folder `evp` beside the exe; self-test
  passes, one new check). The game: `vr_evp_link.cpp` reads `evp.json` (only "fly" yet), writes `evp_state.json`
  (`tabs: freeze, game`, head and hands in the room) `[verified-live: the file written]`.
- The fly camera (`vr_head_pose.cpp` SetFly / FlyOffset, `vr_camera_probe.cpp`): fly on, the pretend head moved 0.5 m
  right and turned 40 degrees: the hand IK targets stayed the same to 0.1 unit (`-647.1 / -686.5` before and after),
  the hands' head stayed at the kept `0 1.7 0`, the picture moved and turned `[verified-live 2026-12-17, n=1]`.
- The Game tab works with no new code (the MCP Game Bridge is in the game). Not run with the app's own window this time
  (evp.json was written by a test loop standing in for it).

## C2-008 more enemies: half-way

- Two routes: `gcmd msg System (spawn <template>)` (the level's own) and `spawn <template> [cm]` =
  `sub_824D9198(template, new name, &pos, &rot, 0)` a set distance in front of the player.
- `spawn Wave_Tarman_CAI01 300` and `Wave_Tarman_CAI02 90` each returned a new object (`43DA8330`, `43E01FE0`), then
  `msg <new name> (SEEKENEMY)`; **no tar man was seen** turning round the room `[verified-live: objects made; the
  creature not seen]`. Two red bars stayed in the HUD panel afterwards (health bars; whose, not read). Next: read the
  new object's position (ILTServer `*(0x82940D10)` +72) and whether it is an AI; try a level spot with tar men.

## C2-007 the tar man's look: prepared, not run

- The archives are FEAR's LTAR format, big-endian (`dev-archive/tools/arch02.py`, `bndl.py`); a level bundle rebuilds
  byte-identical (the reader, `[measured]`). A Mission 1 tar man is the model template `M01_OilMan`
  (`models\chars\ai\m01\oilman\m01_oilman.mdl` -> `M01_Oilman.mesh`), in `m01_0050.bndl`.
- Ready in `D:/condemned-2-read/loose-test/`: an unchanged copy and a MARKED copy (the head texture swapped for a wall
  plaster one) for the loose path `Assets\game\worlds\sp\mission_01\m01_0050.bndl`. Whether a loose bundle beats the
  archive is NOT known (upstream deletes the archives instead). The test needs tar men on screen, which this run
  could not give. Then the Blender step together with Tefa.
- Game content stays in `D:/condemned-2-read/`, never on GitHub.

## Tools made

`build-scripts/c2_to_play.py` (launch to play with pretend controllers, no focus taken), `c2_vb_press.py` (one
controller press), `home_stale_pch.bat` (from The Darkness: the compiler had changed, every file failed), the bridge's
`hudd.seq`, `give`, `gcmd`, `spawn`, `world`.

## b006, the same evening: Tefa's answers on the controls

Tefa: *"the right stick click runs, LG lets go"*, then *"ah o sorry this gun needs LG to grip the gun"* and *"it's only
ashes and hard reset where it is in reverse"*. So b005 had the two-handed rule backwards for this game.

- **The right stick click = run** (the pad's LB); the left grip no longer runs. The game's kick (the pad's right stick
  click) has no Quest button now. `C2_XR_RUN_RS=0` gives back the old map. Simulator, 1.2 s on the stick each
  `[verified-live 2026-12-17, n=1 each]`: plain 276 units, right stick click held 498 (it also turned the walk forward:
  the game runs only forward), left grip held 281.
- **LG held = the left hand on the gun's own grip point** (`IK_Attach`); let go = the left hand on its controller.
  Shotgun, LG held: the left chain's target object is the gun and its target sits about 30 units further along the
  gun than the controller; the "on its controller" counter stands still while held and climbs again after
  `[verified-live 2026-12-17, by the counters]`.
- Installed as b006. The save still untouched.

## b007: the kick by swinging both controllers down `[ID C2-010]`

Tefa, asked where the kick goes now: *"swing both controllers down with force at the same time"*. `vr_kick_logic.h`
(pure, `tests/kick` 8 of 8): both controllers moving down faster than 2 m/s, within 120 ms of each other, = the pad's
right stick click for 120 ms; 0.7 s before the next; one hand alone never kicks. Bridge `kick.on`, `kick.speed`,
`kick.together_ms`, `kick.count`. Simulator `[verified-live 2026-12-17, n=3]`: the right hand alone swung 0.5 m in
0.15 s = no kick; both = kick 1, 2, 3, the leg seen kicking out. Installed as b007.
