# The AISpawner tail: what a mod-spawned tar man needs after `sub_824D9198` (reader, 2026-12-17, round 3)

Static only. Follows `2026-12-17-reader-spawning-enemies.md`.

`AISpawner::Spawn` = `sub_82741A20(this, template, name, &pos, &rot)` `[measured asm]`:
1. reads the spawner's `SpawnedAIName` property (string 0x820741C0) and uses it as the new name when the caller
   gave none;
2. calls `Spawner::Spawn sub_824D92D0(this, template, name, &pos, &rot, this)` (create + `InitialCommand` +
   `SpawnSound`, see the earlier file);
3. `sub_827596A8(hNewObject)` = "is it an AI?": walks the object's class chain (`ILTServer +536`) looking for the
   AI class descriptor at 0x82912664;
4. if so, **`sub_82791F58(this+16, newObject)`**: if the settings block's byte +296 is set, it sends the new AI
   up to six ordinary command messages through `sub_825053E0(*(0x8294F65C), sender, target, text)` =
   CCommandMgr "send message to object" (it looks the target's name up with `ILTServer +512` and builds
   `msg <name> (<text>)`):
   `TEAM <n>` (skipped when the team is 255), `ALIGNMENT <x>`, `AWARENESS <x>`, `AWARENESSMOD <x>`,
   `MOUNT <x>`, `SEEKENEMY` (strings 0x82079B74..0x820795F4).

**So the "brain" is NOT in the tail.** The AI comes alive from its template (its class, its `Oilman`/`TarMan`
records) at creation; the tail only pushes optional team / awareness / seek-enemy orders that an AISpawner
placed in the level was set up with `[inferred]`.

For a mod: after `sub_824D9198(…, "Wave_Tarman_CAI01", "C2VR_Tar01", &pos, &rot, 0)` (or
`msg System (spawn …)`), send through the proven CCommandMgr route:
`msg C2VR_Tar01 (SEEKENEMY)`, and if needed `msg C2VR_Tar01 (AWARENESS Alert)` / `(TEAM 1)`; the exact
values the level's own AISpawners use are in their properties (not read). Mission 1's script also wakes tar men
with `msg <name> (blitz <node> blitzing)` and `animate Tarman_Ent_ThroughFloor` (m01.gamedb strings), which are
the entrances `[measured strings]`. A first live try: spawn one copy near the player, then `SEEKENEMY`.
