# More enemies (C2-008): how the game spawns AI, and the function a mod can call

From: the static reader of the 2026-12-17 live session. Static only (generated code + `default.bin`, base disc
xex; addresses are OURS, not upstream's title-update ones). Mission 1 data read from the player's own archive in
`D:/condemned-2-read/` (scratch).

## 1. The game spawns from TEMPLATE objects placed in the level `[measured]`
- Levels place "template" objects (an AI with all its properties, not in the world yet). Mission 1's script
  spawns tar men with `msg System (spawn Wave_Tarman_CAI01)` etc. (`m01.gamedb`; list in the archives file).
- Strings: `Template`, "Target object '%s' is not a template object!", "Template Object '%s' does not exist !",
  `Spawner` / `AISpawner` classes (RTTI `.?AVSpawner@@` 0x828FBA20, `.?AVAISpawner@@` 0x82915C80, `.?AVSystem@@`).
- A template exists only in levels that placed one: "a tar man" can be spawned only where the level has a tar
  man template (Mission 1: `Wave_Tarman_CAI01..04`, `WaveR_Tarman_CAI01..06`, `Med_tarman01/02`,
  `TarManW_CAI_01..04`, ...; which of these are templates vs live objects is a per-object flag, not yet read).

## 2. Three ways in, cheapest first
**a) A command string (no new code; the bridge's `gcall` route from the weapons file):**
`CCommandMgr::Process` = `sub_82505190(*(u32*)0x8294F65C, "msg System (spawn Wave_Tarman_CAI01)", 0, 0, 0)`.
- `System` message table (static init `sub_8288E4C0`, table 0x828FC3A0): `SPAWN` 1..2 args, validator
  `sub_824DF820`, handler `sub_824DF298` -> `sub_824DF1F0`: looks the template up, copies its create-struct and
  calls `ILTServer::CreateObject` -> the copy appears at the TEMPLATE'S OWN position, with its own name
  `[measured asm; meaning inferred]`. Spawning the same template twice: whether a duplicate name is refused at
  run time is unknown (the "already exists" check is in a validator) `[open]`.
- Spawner objects: `msg <SpawnerName> (SPAWN [newname])` spawns its `Target` template at the spawner;
  `msg <SpawnerName> (SPAWNFROM <objectName> [newname])` at a named object's position/rotation. Table at
  0x828FBA58 (init `sub_8288D5E0`): SPAWN validator `sub_824D9518`, handler `sub_824D8F48` ->
  `Spawner::HandleSpawnMsg sub_824D8BC8`; SPAWNFROM validator `sub_824D96E8`, handler `sub_824D8FB8` ->
  `sub_824D8CD0` `[measured asm]`.

**b) The function to call with a name AND a point (for a mod):**
`sub_824D9198` = SpawnObjectTemplate `[measured asm; name inferred from the FEAR SDK shape]`:
- r3 unused (overwritten); **r4 = template name** (guest char*); **r5 = new object name** (guest char*, make it
  unique, e.g. "C2VR_Tar01"); **r6 = &position** (3 floats, game units = cm); **r7 = &rotation** (quaternion
  x,y,z,w, 4 floats); r8 = a word stored in the create-struct (+48; callers pass 0).
- Inside: template = `sub_824F90D8(*(u32*)(*(u32*)0x8294C908 + 0xACA0), name)`; create-struct copied by
  `sub_824D8E30`; pos/rot written; name set by `sub_821A5AE0`; then `ILTServer (*(0x82940D10))->vtbl[+164]
  (class, &ocs)` = CreateObject. Returns r3 = the new object (0 if no such template).
- Its only direct caller is `Spawner::Spawn` = `sub_824D92D0` (Spawner vtable 0x8203399C, slot +80), which
  also reads the spawner's `SpawnSound`, `SoundRadius` and runs its `InitialCommand` after creating.
  `AISpawner` overrides that slot with `sub_82741A20` (vtable 0x82074164): Spawner::Spawn, then
  `sub_827596A8` and `sub_82791F58`, likely AI set-up `[inferred]`. **For AI, an AISpawner-equivalent tail may
  be needed after `sub_824D9198`** so the new tar man actually thinks; test plain first.

**c) Call it from the frame-end hook** (`sub_82122EA8`, where the bridge's `BRIDGE_CMD_ON_FRAME` jobs run):
same thread the level script uses `[inferred]`. With the bridge: `gstr "Wave_Tarman_CAI01"` -> A,
`gstr "C2VR_Tar01"` -> B (note: `gstr` reuses ONE slot; put the second string with `gbuf` + a memory write, or
extend `gstr` to take a slot), `gbuf` -> P for pos (3 floats) + rot (4 floats), then
`gcall 824D9198 0 A B P P+12 0`. Position: the player's position from `ILTServer +72 GetObjectPos` of the player
object, plus 200 units forward.

## 3. Engine interfaces seen on the way `[measured offsets; names inferred]`
ILTServer `*(0x82940D10)`: +64 GetObjectRotation(obj,&rot), +72 GetObjectPos(obj,&pos), +92 (handle->obj),
+164 CreateObject(class, &ocs), +440 find object by name (used by SPAWNFROM). Database `*(0x82966BA8)` +176 =
get string attribute (e.g. `Target`, `SpawnSound`, `InitialCommand`). ILTCommon(?) `*(0x829643F8)` +132.

## 4. Not found / open
- No debug "spawn <class> <record>" console command in the image (strings `SpawnObject`, `GiveWeapon`, `god`
  absent) `[measured]`.
- Which AI database record and model the Mission 1 tar men use (see the archives file) `[open]`.
- Whether a template spawned through `sub_824D9198` outside an AISpawner gets its AI brain `[open, needs a run]`.
