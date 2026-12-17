"""c2_to_play.py [test folder] -- Condemned 2 VR on the pretend headset: launch the test copy, drive the title screens
and the main menu with VR Bench's pretend controllers (no keyboard, no window focus taken), load the latest save
(Single Player -> Continue game), and end when the level is live (the hand IK's first solve in the log).

2026-12-17. KNOWN.md (ai-game-control-profiles/routes/condemned-2): START six times about 5 s apart reaches the main
menu; A = Single Player, A = Continue game; ~35 s to the level on this PC. The left menu button held = START.
VR Bench must be on for the exe first (`vrbench.py start <exe>`). Refuses a folder whose name has no "test" in it.
"""
import glob, os, subprocess, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
FOLDER = sys.argv[1] if len(sys.argv) > 1 else "C:/NonSteam/condemned-2/build-test-c2-home"
START_PRESSES = 7        # one more than KNOWN.md's six: an extra START on the main menu does nothing
START_GAP_S = 4.5
LEVEL_WAIT_S = 120
READY_MARK = "[C2IK] set-up"   # the hand IK sets its chains up once the player exists in a level


def press(*args):
    subprocess.run([sys.executable, os.path.join(HERE, "c2_vb_press.py"), *map(str, args)], check=False)


def newest_log():
    logs = glob.glob(os.path.join(FOLDER, "logs", "*.log"))
    return max(logs, key=os.path.getmtime) if logs else None


if "test" not in os.path.basename(os.path.normpath(FOLDER)):
    sys.exit("refused: not a test folder")
before = newest_log()
subprocess.run(["powershell", "-ExecutionPolicy", "Bypass", "-File", os.path.join(FOLDER, "c2_vr_sim.ps1")], check=True)
time.sleep(8)
for _ in range(START_PRESSES):
    press("menu", 1.0, "l")
    time.sleep(START_GAP_S)
press("a")
time.sleep(3)
press("a")
t0 = time.time()
while time.time() - t0 < LEVEL_WAIT_S:
    log = newest_log()
    if log and log != before:
        with open(log, encoding="utf-8", errors="replace") as f:
            if any(READY_MARK in line for line in f):
                print(time.strftime("%H:%M:%S"), "IN PLAY", os.path.basename(log), flush=True)
                sys.exit(0)
    time.sleep(1.0)
print("STUCK: no level after", LEVEL_WAIT_S, "s", flush=True)
sys.exit(3)
