# ACQUIREWEAPON past the pre-check, switching, world name, current weapon, bundle loading (reader, 2026-12-17, round 2)

Static only (our BASE image / generated code). Answers the session's live result: `msg Player (ACQUIREWEAPON
Shotgun_Pump|Handgun_38|Pipe)` through `sub_82505190` returns 1, nothing appears in hand.

## 1. What ACQUIREWEAPON does (server side) `[measured asm; names inferred]`
Player message table (static init `sub_82889E18`, table 0x828F8E18; class `CPlayerObj`, RTTI 0x828F9904):
`ACQUIREWEAPON` validator `sub_824A2C50`, handler `sub_824B35D0`:
1. dynamic_cast to the player, joins the args into a 32-byte text (`sub_826A6418`), calls **`sub_824B0A68(player, "Weapon[,Ammo]")`**.
2. `sub_826C4BF0` splits on `,`: weapon = `sub_826C3708(WeaponDB, name)` ("CWeaponDB::ReadWeapon() - Unknown weapon
   %s" if not found); ammo = the second word, else the weapon's `AmmoName` attribute.
3. Gives up silently if the weapon (or the ammo) is in WeaponDB+372, the multiplayer `CanServerRestrict` list
   (empty in single player `[inferred]`).
4. **`sub_824F1DA0(player+3524 = CArsenal, weapon, ammo, SelectionAmount, 1, 255)` = ObtainWeapon**:
   - gives up if the weapon is not in WeaponDB's player-weapon list (WeaponDB+388, a vector: begin `*(db+392)`,
     end `*(db+396)`, `sub_826C4E20` = index, 0xFFFF = none);
   - **if the weapon `TakesInventorySlot` and the arsenal has no free slot, it gives up silently** (slot count u16
     at arsenal+4, slot array `*(arsenal+24)` of weapon records, `sub_824F15D8` = slot holding it, `sub_824F1658`
     = first empty slot);
   - otherwise writes the record into the slot, then `sub_825111C8(*(arsenal+16), weapon, ammo, amount, ...)`
     (the weapon list proper), and also obtains its `LinkedWeapon` if any.
5. If the weapon is not `IsGrenade`: **`sub_824A98D8(player, weapon, 1, 0, 1, 1)` = ChangeWeapon**. On the server this
   only SENDS a message (id 129, then *(player+2848), the weapon record, three flags, the ammo record) to the
   player's client `*(player+2844)` through `ILTServer +460`; nothing is sent if that client handle is 0.
   So ACQUIREWEAPON = add + switch, and the visible switch happens on the CLIENT.
   NB `sub_824F1DA0`'s return value is ignored: the handler does not report failure, and `CCommandMgr::Process`
   returning 1 only means the command was accepted.

Other player messages (all in the same table; arg counts include the message name):
| message | args | handler -> worker |
|---|---|---|
| `CHANGEWEAPON <Weapon>` | any | `sub_824B3660` -> `sub_824B0BD0(player, name, 1, 1)` |
| `INSTANTSWITCH <Weapon>` | any | `sub_824B36E8` -> `sub_824B0BD0(player, name, 0, 0)` (no animation) |
| `LASTWEAPON` | none | `sub_824B2AA8` |
| `RESETINVENTORY` | none | `sub_824B50B0` |
| `ACQUIREAMMO / ACQUIREMOD / ACQUIREGEAR` | any | `sub_824A2AC0 / sub_824A2B50 / sub_824A2BC0` |
| `GRENADEOVERRIDE <rec>` | 1 | `sub_824AF330` |
| `CHANGEMODEL <model>` | 1 | `sub_824A0148` |
No DROP / HOLSTER / SELECTWEAPON message exists for the player `[measured: full table, 62 entries]`.
`sub_824B0BD0`: weapon = by name; **only switches if the player already CARRIES it** (`sub_82435F88(player+708, rec)`
finds it and its byte +64 is set); then `sub_824A98D8(player, rec, 1, 0, flag, flag)`, the same send to the client.

### Client side of the switch (what decides "nothing in hand") `[measured asm; meaning inferred]`
- **Client `PlayerWeaponMgr` = `*(Player + 200)`** (Player = the client object at `*(*(0x829343B4)+608)`; four
  callers do `lwz r3,200(Player)` before the change call). Its owner is at mgr+4; **inventory = `*(Player+236)`,
  whose `*(inv+188)` is a byte array "carries weapon #i"**, i = the weapon's index in WeaponDB+388
  (`sub_82369190` = HasWeapon).
- Client ChangeWeapon = `sub_8236E7C8(mgr, weaponRec, ammoRec, -1, 1, 1)`; `sub_8236EE58` re-tries a stored one.
  It first asks `sub_8236DEA8(mgr, rec)` (can switch now?). **If refused, it PARKS the request: mgr+504 = record,
  mgr+508 = ammo, returns 0.** Per-weapon client objects: `*(mgr+456)[index]` (CClientWeapon*); `sub_823B1730`
  checks one is usable.
- **Live checks that separate the causes** (one `gmem` each, after the command):
  a) server slot: CPlayerObj+3524 -> u16 at +4 (slot count), `*(+24)` slot records: is 404C1708 there?
     (needs the SERVER player object; the client Player is not it).
  b) client flags: `*( *(Player+236) + 188 )[index of 404C1708 in *(WeaponDB+392)..]` = 1?
  c) parked: `*(PWM+504)` == 404C1708 -> the client refused the switch at that moment (state, e.g. animation or
     the flashlight-only pose).
  d) `*(PWM+456)[index]` == 0 -> no client weapon object for it (its model not loaded) `[hypothesis]`.

## 2. Which level is loaded, and which weapons that level can show
- **World name**: `IWorldClientBSP` interface = `*(u32*)0x829281BC` (registered as "IWorldClientBSP.Default",
  holder 0x829281C4). `CClientShell::DoLoadWorld` (`sub_82190878`) compares the new world name (stricmp
  `sub_821126D0`) with `obj->vtbl[+36]()`; +28 = IsLoaded. So: `obj = *(0x829281BC)`, `fn = *(*(obj)+36)`,
  `gcall fn obj` -> r3 = char* world name `[inferred-static; one gcall proves it]`.
- **Weapons each level ships** (from every level's `.lvbndl` manifest, decompressed; mesh names; MP/fc levels in
  the scratch file `D:/condemned-2-read/weapons-per-level.txt`) `[measured]`:
  - m01: 2x4, 2x4_nails, ac_support, brace, brick, champaign_bottle, conduit, crowbar, crutch, pipe, pipe_gas,
    pipe_lever, pipe_steam, prosthetic_arm, **revolver_38, shotgun_pump**, taser, tv
  - m02: baseball_bat, beaker_stand, bedpost, brick, combat_shotgun, conduit, flashlight, handgun_9mm, pipe,
    revolver_38, shotgun_pump, shovel, subgun, taser, toilet_seat
  - m03: assault_rifle, baseball_bat, brick, conduit, double_barrel, handgun_44, handrail_subway, pipe, pipe_*,
    prosthetic_arm, rebar_straight, shotgun_pump, taser, toilet_seat, track_light
  - m04: brick, conduit, golf_club, handgun_9mm, large_plank, large_wrench, pipe, pipe_*, rebar_straight,
    revolver_38, rip_hammer, saw_lollypop, subgun, taser
  - **m05: assault_rifle, combat_shotgun, conduit, handgun_9mm, pipe_gas, pipe_steam, pistol_22, taser
    (NO shotgun_pump, NO revolver_38, NO pipe)**: if the unknown level is Mission 5, all three tries asked for
    weapons whose models are not in that level.
  - m06: baton, battleaxe(_2h), brick, broadsword, crossbow(_museum), crowbar, double_barrel, handgun_9mm,
    paper_cutter, pipe, short_sword, shotgun_pump, spraycan, subgun, taser, war_hammer
  - m07: assault_rifle, combat_shotgun, deer_antler, fire_poker, frying_pan, golf_club, handgun_44, m07_blaster,
    pipe, pool_ball, rifle_lever, shotgun_pump, taser, toilet_seat
  - m08: assault_rifle, bowling_ball/pin, brick, conduit, foosball, handgun_9mm, meat_cleaver, pipe, pistol_22,
    rebar_bent/straight, rifle_lever, shotgun_pump, spraycan, taser, toilet_seat, ...
  - m09: assault_rifle, baseball_bat, brace, broadsword, double_barrel, fireaxe, large_plank, pipe, pistol_22,
    shotgun_pump, shovel, stanchion, taser
  - m10: assault_rifle, crossbow, drive_shaft, large_wrench, nail_gun, pipe, pipe_elbow, pistol_22,
    rebar_straight, rifle_lever, shotgun_pump, taser, tire_iron
  - m11: assault_rifle, conduit, drive_shaft, fireaxe, handgun_9mm, large_wrench, pipe, pipe_elbow, pipe_lever,
    rebar_straight, shotgun_pump, taser
  Mesh name -> record: revolver_38 = Handgun_38, pistol_22 = Handgun_22, combat_shotgun = Shotgun_Riot,
  double_barrel = Shotgun_Double, subgun = Subgun_Street, assault_rifle = Rifle_Assault (upstream's table).
  A level is split into several `_000N.bndl` parts, so "in the manifest" is not proof it is in memory at that spot.
- A live list of loaded bundles: no global list found yet; upstream builds its own by hooking the reader.

## 3. The player's current weapon and carried weapons (client) `[measured asm; meaning inferred]`
- `PWM = *(Player+200)`. **Current client weapon object = `*(PWM+472)`; its weapon record = `*(*(PWM+472)+524)`**,
  its ammo record = +528. Previous weapon = `*(PWM+500)`. Parked request = +504 / +508. Flag byte +484 and record
  +580 drive the re-try in `sub_8236EE58`.
- Carried list (for the wheel): walk WeaponDB+388 (records `*(db+392)` .. `*(db+396)`, 4 bytes each, db =
  `*(0x82967040)`) and keep index i where `*(*(Player+236)+188)[i]` != 0. Names: compare records against
  `sub_826C3708(db, "<name>")` for the 47 known names (no record-name call located yet).
- Server side: CArsenal = CPlayerObj+3524 (slot count u16 +4, slot records `*(+24)`, weapon list `*(+16)`).

## 4. Bundle loading in OUR base image (upstream equivalents) `[measured]`
- **Engine pointer: `*(u32*)0x82932814`: the SAME address as upstream's TU constant.** Resource manager =
  `engine->vtbl[+0x14](engine)`; **LoadBundle = `rm->vtbl[+0x68](rm, "path\\x.bndl")` -> handle; release =
  `rm->vtbl[+0x6C](rm, handle)`**. Seen exactly so in `sub_82327D28` (loads "Interface\\Startup.bndl", keeps
  the handle at +912) and `sub_8232B070` ("Interface\\Shell.bndl", +920); `sub_82325778` releases both through
  slot +0x6C and zeroes the field. (Upstream releases through a direct function, TU 0x821B1010; the slot is the
  base equivalent, no address needed.)
- So "give a weapon from another mission" = LoadBundle("Worlds\\SP\\Mission_0N\\M0N_0000.bndl") on the game
  thread, then ACQUIREWEAPON; release the handle before the next level loads (upstream hooks its
  LoadStartingBundle for that; our equivalent of that hook is not located) `[inferred]`. Upstream found loading a
  whole mission bundle mid-level caused "asset interference" in 0.4.0; their 0.5.1 does it only at level start.

## 5. QuickBMS refusal (for the report)
The refused call was a Bash command, run in a scratch folder:
`cd D:/condemned-2-read/quickbms/x && timeout 300 ./quickbms_4gb_files.exe -Y -f "{}yeti.gamedb;{}m01.gamedb;...;{}oilman{};..." D:/condemned-2-read/bms/condemned2.bms C:/NonSteam/condemned-2/app/Assets/Layer01.Arch02 D:/condemned-2-read/x1`
(read the archive, write the extracted files to the scratch folder; the exe came from upstream's pinned zip,
SHA-256 matching). The answer was: "Permission for this action was denied by the Claude Code auto mode
classifier. Reason: [Undermining Oversight]." It was not retried; our own decoder did the work instead.
