# Condemned 1 VR (linkazoid91) built physical melee on the prequel's own melee collision: the closest prior art for step 4

**Status:** 🆕 new · **Priority:** high (the next job after the hands: real melee swings, step 4 of the
hands-and-melee plan). The 2026-09-23 topic listed a `condemned-vr` with "no public link"; it is public.

## What is public

**linkazoid91/condemned-vr** (GitHub, MIT, derived from DR-89's MIT F.E.A.R. VR; created 2026-08-04, last push
2026-08-30): an OpenXR VR mod for the Steam release of *Condemned: Criminal Origins* (1.0.314.0) with stereo, head
tracking, motion controls, arm IK, and an M5 milestone building controller-driven physical melee. Read in the
repository viewer: README, `docs/CONDEMNED-M5.md`, `docs/CURRENT_STATE.md` `[reported 2026-12-12]`. No code was
copied; what follows is their design in our words.

**Their target (M5):** a melee weapon is a physical item following the hand, not an animation pointed at the
controller; damage depends on real contact speed; the hit itself goes through **the game's own impact and damage
path**, so material effects, sounds, enemy reactions, weapon wear and damage rules stay the game's.

**How they hooked it (Condemned 1 addresses, for the shape only):** the game's melee controller switches collision
records on, updates their physics bodies every frame, builds each body's transform, and has a collision callback that
resolves the other body, contact point, normal and surface, then makes the only call into the impact dispatcher. They
keep that machinery and change what drives it:

1. **Keep the game's melee collision body alive all the time**, not only during the attack animation's window, and
   replace its shape with a per-weapon capsule (base, tip, radius) driven from the controller pose.
2. **Seed it once:** the game only creates the body on its first attack. They "prime" it with one short pulse of the
   game's own attack command on equip (100 ms), with the impact dispatch blocked during that seed.
3. **Accept a hit only when the swing is fast enough**, measured on the weapon tip every sample. Tuned live for the
   pipe: **Hit Speed 7.25 m/s**; across one run all 446 too-slow contacts were at 0.08-7.19 m/s and all 16 accepted
   ones at 7.26-13.87 m/s.
4. **Once per target per swing, several targets allowed.** Re-arming by distance travelled failed (at 8-10 m/s the tip
   travels a metre in one follow-through, so the same enemy was hit two or three times). What worked: a target stays
   latched until the tip has dropped **below 2.00 m/s for three samples in a row** (plus a 0.12 m travel guard). A first
   run of that design (66 accepted hits, 55 re-arms) still had two same-target doubles: one bad tracking sample in mid-swing
   cleared every latch. The fix keeps all latches through a bad sample (only a real tracking loss or a weapon change
   clears them); their later accepted run had 14 hits, 11 re-arms, two multi-target swings and no same-target hit
   before a re-arm. Also: one enemy reports contacts on different body parts, so the latch is per enemy, not per part.
5. **Weapon differences are data, not code:** a profile per game weapon (grip, capsule, mass, hit speed), tuned and
   saved from an in-headset menu with a visible collider wireframe.
6. **A finding we would hit too:** enemies reacted (dodged, blocked) only to the game's own attack command, not to a
   purely physical swing. Their fix in progress: send the game's attack command when the swing crosses the speed
   threshold, so the AI "sees" the attack coming. Blocking worked with a trigger tap on the game's block command.
7. Every step "fails closed": stale tracking, an unknown weapon, or a lost game object turns the physical path off.

**Also new since our 2026-11-14 topic:** TheFreeMike's F.E.A.R. VR v1.8.5 (11-14) made melee "deliberate": "merely
brushing an enemy is insufficient", and held-gun strikes do more damage than incidental contact; v1.9.x still lists the
melee door-bash stun as open `[reported]`.

## Why it matters here

- **Same studio, same family of code.** Condemned 2 has `CServerMeleeCollisionController` with an "EnableCollisions"
  message and the attack kinds `MAT_Forehand`, `MAT_Backhand`, `MAT_RightOverHand`, `MAT_LeftOverHand`
  (our note `modding-notes/2026-11-12c-the-games-own-arm-ik.md`); Condemned 1's mod hooks a melee controller that
  "enables collision records". The parts are very likely the same design one game later `[inferred-static]`; the
  addresses are not (ours is an Xbox 360 recompile).
- It answers the open design questions of step 4 with live-tested numbers: where the hit comes from (the game's own
  callback and dispatcher), how fast is a swing (start near 7 m/s at the tip), how not to double-hit (latch per target,
  re-arm on slow-down, not on distance), and the AI-reaction trap.
- Our hands already follow the controllers through the game's own arm IK (`[ID C2-001]`), the same idea as their
  arm IK; the weapon then rides the hand.

## Next step

Static, no game needed: in our recompiled code, find (1) where `CServerMeleeCollisionController` enables its collision
records and the per-frame body update, (2) the collision callback and the impact dispatcher it calls, and (3) the
attack and block commands. Then a first live test like theirs: drive the body from the right controller with all
damage blocked, and log contacts against a wall (position, normal, speed).

## Sources

- linkazoid91 and the Condemned VR contributors, condemned-vr (README, docs/CONDEMNED-M5.md, docs/CURRENT_STATE.md) —
  https://github.com/linkazoid91/condemned-vr
- DR-89 and the F.E.A.R. VR contributors, fear-vr (the base it derives from) — https://github.com/DR-89/fear-vr
- TheFreeMike, F.E.A.R. VR (CONTROLS, HISTORY, release notes v1.8.5 to v1.9.1) — https://github.com/thefreemike31/fear-vr
