# Physical melee: the prequel's VR mod already did it on the same melee machinery (/gr, 2026-12-12)

The board's hands row ends: *"Then step 4, physical melee (`CServerMeleeCollisionController`, `MAT_Forehand /
Backhand / RightOverHand / LeftOverHand`)"*, and the dossier has no melee section yet.

Found: Condemned 1's VR mod (linkazoid91/condemned-vr, MIT) runs physical melee through the prequel's own melee
controller: its collision body is kept on all the time, shaped per weapon and driven by the controller; hits count
only above about 7.25 m/s at the weapon tip; each enemy is latched until the tip stays under 2 m/s for three samples;
the body has to be seeded once with the game's attack command; enemies only react to that command, not to a physical
swing `[reported 2026-12-12, their design notes and live-run numbers]`. Condemned 2's `CServerMeleeCollisionController`
("EnableCollisions") is very likely the same design one game later `[inferred-static]`.

Suggested change: open a dossier section for step 4 with three static targets (where the controller enables its
collision records and updates the body each frame; its collision callback and the impact dispatcher it calls; the
attack and block commands), and the first live test: the body driven by the controller with all damage blocked,
contacts logged against a wall. Detail:
[`external-research/topics/2026-12-12-condemned-1-vr-physical-melee-the-closest-prior-art.md`](../../external-research/topics/2026-12-12-condemned-1-vr-physical-melee-the-closest-prior-art.md).
