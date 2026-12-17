# Two-handed guns (C2-005): the off-hand socket, and how to read it at run time (reader, 2026-12-17, round 3)

Static only. Gun model files (`.mdl`, loose archive entries) decompressed to `D:/condemned-2-read/guns/`.

## 1. The game's own off-hand rule: every two-handed gun names `IK_Attach` `[measured]`
- The player animations bundled with each two-handed gun carry the model key **`IK ON LeftArm Weapon IK_Attach`**
  (chain `LeftArm`, sync target = the held weapon, socket `IK_Attach`): found in `shotgun_pump.mdl`,
  `assault_rifle.mdl`, `rifle_lever.mdl`, `combat_shotgun.mdl`, `doublebarrel.mdl`, `subgun.mdl`.
- **Each of those gun models has a socket called `IK_Attach`.** One-handed guns (`revolver_38.mdl`,
  `handgun_9mm.mdl`) have neither the key nor the socket.
- `shotgun_pump.mdl` names: nodes `base, Shotgun, HandleJnt, ShellJnt, CartridgeGdJnt, CarrierJnt, PumpJnt,
  HammerJnt, TriggerJnt, BoltJnt`; sockets `Top, Bottom, Breach, Physics, Normal, break1, Flash, IK_Attach,
  CriticalImpact, Throw`. There is no Foregrip/Handguard/LeftHand name; the pump is the node **`PumpJnt`**.
  Whether `IK_Attach` is parented to `PumpJnt` (so it slides with the pump) was NOT decoded (socket parent
  index in the LDOM layout not parsed) `[open]`: one live comparison settles it (below).
- Other guns: assault rifle nodes `trigger, clip`; lever rifle `Lever, Bolt, Hammer`; combat shotgun `Slide,
  Cartridge, Shell_Release`; double barrel `Lever, Release`; subgun `Clip, Slide, Ejection`.
- `sub_82396D30` (11-12c note) is the parser of that key; so the game ALREADY puts the left hand on
  `IK_Attach` while those animations play.

## 2. The held weapon's model object `[measured asm; layout inferred]`
- `W = *(PWM+472)` (the current CClientWeapon; record at W+524, proven live). Inside it are two per-hand blocks
  (the database's `RightHandWeapon` / `LeftHandWeapon`): **right at W+40, left at W+280** (`sub_823BCDE0` calls
  the per-hand set-up `sub_823BC6F0` with `W+40` and `W+280`, reading `SwapSockets`, `MuzzleSocket`,
  `BreachSocket`).
- In a per-hand block H: **H+16 = the hand-held model's object handle** (passed as the object to ILTModel
  GetSocket), H+148 = the hand's weapon record, H+152 = an index (-1 = none), H+52 = a socket handle filled by
  GetSocket. So **the gun in the right hand = `*(W+56)`** (`sub_823BCDE0` itself tests `*(W+56)` first).
- ILTModel = `*(0x829643F0)`: vtable +8 **GetSocket(obj, "name", &hSocket)** (returns 0 = OK, as used here),
  +12 **GetSocketTransform(obj, hSocket, &transform, bWorld)** (transform = 3 floats position + 4 floats
  quaternion), +48 GetNode(obj, "name", &hNode), +88 GetNodeTransform(obj, hNode, &transform, bWorld)
  (11-12c note).

## 3. Putting the left hand on the pump
- Read, per frame (game thread): `obj = *(W+56)`; once: `GetSocket(obj, "IK_Attach", &s)` and
  `GetNode(obj, "PumpJnt", &n)`; each frame `GetSocketTransform(obj, s, &t, 1)`.
- **Live check for the open point:** pump the shotgun (fire) and log both `IK_Attach` (socket) and `PumpJnt`
  (node) world positions: if they move together, the socket is on the pump; if `IK_Attach` stays still,
  use `PumpJnt` (plus a small offset) as the target.
- Cheapest wiring with the IK code we already have: the left `LeftArm` chain slot reads its target from
  chain+56 (target object) and chain+60 (socket) when the object is set (`sub_82396130`). Setting chain+56 =
  `*(W+56)` and chain+60 = the `IK_Attach` socket handle makes the GAME fetch the socket transform itself,
  every frame, exactly as its own `IK ON LeftArm Weapon IK_Attach` key does `[inferred]`. The controller then
  only drives the right hand (the gun) and the left hand rides the pump.
- With the bridge: `gstr "IK_Attach"` -> A; `gbuf` -> B; `fn = *(*(*(0x829643F0))+8)`;
  `gcall fn *(0x829643F0) *(W+56) A B` -> r3 = 0, socket at `*(B)`; then `fn12 = *(vtbl+12)`,
  `gcall fn12 ILTModel obj *(B) B+16 1` -> 7 floats at B+16.
