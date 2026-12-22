#!/usr/bin/env python3
# Runs the host test build with scripted cabinet keys and checks what happened. See buttons_test.sh.
import os, re, shutil, subprocess, sys
out = sys.argv[1]
exe = os.path.join(out, "nba_host")
# SDL scancodes of the cabinet
A, B, C, D, E, I, K, L, M, N = 4, 5, 6, 7, 8, 12, 14, 15, 16, 17
S1, S2, SEL2 = 30, 31, 38
RIGHT, LEFT, DOWN, UP = 79, 80, 81, 82
PGUP, HOME, END, PGDN = 75, 74, 77, 78
fails = []

def check(name, cond, what):
    if not cond:
        fails.append(f"{name}: {what}")
        print(f"FAIL {name}: {what}")

def tap(t, sc, n=4):
    return [f"{t}:{sc}:d", f"{t + n}:{sc}:u"]

def run(name, keys, end, game=True, ini=None):
    d = os.path.join(out, name)
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
    shutil.copy(exe, d)          # the app keeps its settings and saves beside the program
    if ini:
        open(os.path.join(d, "nbajam_recomp.ini"), "w").write(ini)
    env = dict(os.environ, HOME=d, SDL_VIDEODRIVER="offscreen", SDL_AUDIODRIVER="dummy", NBA_TEST_FAKE="1", NBA_TEST_PROBE="1",
               NBA_TEST_SIZE="640x480", NBA_TEST_KEYS=";".join(keys), NBA_TEST_EXIT=str(end))
    args = [os.path.join(d, "nba_host")] + (["--game", "nbajamte"] if game else [])
    r = subprocess.run(args, env=env, capture_output=True, text=True, timeout=120)
    open(os.path.join(d, "log"), "w").write(r.stderr)
    ins, sts = {}, {}
    for line in r.stderr.splitlines():
        m = re.match(r"IN (\d+) p1=(\S*) p2=(\S*) test=(\d) service=(\d)", line)
        if m:
            ins[int(m[1])] = (m[2], m[3], int(m[4]), int(m[5]))
        m = re.match(r"ST (\d+) screen=(\d) menu=(\d) game=(-?\d+) page=(-?\d+) row=(-?\d+) sel=(-?\d+)", line)
        if m:       # the state at the start of a pass, before its keys
            sts[int(m[1])] = dict(screen=int(m[2]), menu=int(m[3]), game=int(m[4]), page=int(m[5]), row=int(m[6]), sel=int(m[7]))
    last = max(sts) if sts else 0
    return r.returncode, ins, sts, last, d

# screens: 0 launcher, 4 game
# 1. every game button of both players, one at a time
keys, want, t = [], [], 20
for sc, p, ch in [(UP, 0, "U"), (DOWN, 0, "D"), (LEFT, 0, "L"), (RIGHT, 0, "R"), (A, 0, "s"), (B, 0, "p"), (C, 0, "t"), (I, 0, "c"),
                  (PGUP, 1, "U"), (PGDN, 1, "D"), (HOME, 1, "L"), (END, 1, "R"), (K, 1, "s"), (L, 1, "p"), (M, 1, "t"), (SEL2, 1, "c")]:
    keys += tap(t, sc); want.append((t + 2, p, ch, sc)); t += 8
unused = []
for sc in [D, E, 9, N, 18, 19]:     # D E F and N O P: nothing in the game (P must not pause either)
    keys += tap(t, sc); unused.append((t + 2, sc)); t += 8
rc, ins, sts, last, _ = run("buttons", keys, t + 5)
check("buttons", rc == 0, f"exit code {rc}")
for f, p, ch, sc in want:
    got = ins.get(f, ("?", "?", 0, 0))
    check("buttons", got[p] == ch and got[1 - p] == "" and got[2] == 0 and got[3] == 0, f"scancode {sc}: board got {got}, want p{p + 1}={ch}")
for f, sc in unused:
    got = ins.get(f)
    check("buttons", got is not None and got[0] == "" and got[1] == "" and sts[f]["menu"] == 0, f"unused scancode {sc}: {got} menu={sts.get(f, {}).get('menu')}")

# 2. Start: held back a moment, then given; with free play off a coin first
for ini, coin in [(None, False), ("[dips]\nfree_play=0\n", True)]:
    for sc, p in [(S1, 0), (S2, 1)]:
        name = f"start{p + 1}_{'coin' if coin else 'free'}"
        rc, ins, sts, last, _ = run(name, tap(20, sc, 30), 80, ini=ini)
        st = [f for f, v in ins.items() if "S" in v[p]]
        cn = [f for f, v in ins.items() if "c" in v[p]]
        check(name, st and min(st) >= 26 and max(st) >= 48, f"Start frames {st[:3]}..{st[-3:]}")
        check(name, (len(cn) == 4 and max(cn) < min(st)) if coin else not cn, f"coin frames {cn}")
        check(name, all("S" not in v[1 - p] for v in ins.values()), "other player got Start")

# 3. menu chords open the pause menu, nothing of them reaches the board, and a second chord closes it
for name, a, b in [("chord12", S1, S2), ("chord21", S2, S1), ("chordSel1", I, S1), ("chordSel2", SEL2, S2), ("chordStartSel", S1, I)]:
    keys = [f"20:{a}:d", f"22:{b}:d", f"30:{a}:u", f"31:{b}:u", f"50:{a}:d", f"52:{b}:d", f"60:{a}:u", f"61:{b}:u"]
    rc, ins, sts, last, _ = run(name, keys, 90)
    check(name, sts[40]["menu"] == 1, "menu did not open (or closed again on release)")
    check(name, sts[80]["menu"] == 0, "second chord did not close the menu")
    check(name, all("S" not in v[0] + v[1] for v in ins.values()), "Start reached the board")

# 4. Start or Select alone close the menu
for name, sc in [("close_s1", S1), ("close_s2", S2), ("close_sel1", I), ("close_sel2", SEL2)]:
    rc, ins, sts, last, _ = run(name, [f"20:{S1}:d", f"21:{S2}:d", f"25:{S1}:u", f"26:{S2}:u"] + tap(40, sc), 70)
    check(name, sts[35]["menu"] == 1 and sts[60]["menu"] == 0, "not closed")
    check(name, all("S" not in v[0] + v[1] and "c" not in v[0] + v[1] for f, v in ins.items() if f > 30), "the closing key reached the board")

# 5. menu navigation with both players' keys
open_menu = [f"20:{S1}:d", f"21:{S2}:d", f"25:{S1}:u", f"26:{S2}:u"]
keys = open_menu + tap(40, DOWN) + tap(50, PGDN) + tap(60, PGUP) + tap(70, UP) + tap(80, E) + tap(90, D) + tap(100, B)
keys += [f"120:{S1}:d", f"121:{S2}:d", f"125:{S1}:u", f"126:{S2}:u"] + tap(140, L)
keys += [f"160:{S1}:d", f"161:{S2}:d", f"165:{S1}:u", f"166:{S2}:u"] + tap(180, A)     # first row: Resume
keys += [f"200:{S1}:d", f"201:{S2}:d", f"205:{S1}:u", f"206:{S2}:u"] + tap(220, K)
rc, ins, sts, last, _ = run("menu_nav", keys, 240)
check("menu_nav", sts[48]["row"] == sts[35]["row"] + 1, "down")
check("menu_nav", sts[58]["row"] == sts[35]["row"] + 2, "player 2 down")
check("menu_nav", sts[68]["row"] == sts[35]["row"] + 1, "player 2 up")
check("menu_nav", sts[78]["row"] == sts[35]["row"], "up")
check("menu_nav", sts[88]["page"] == sts[78]["page"] + 1, "button 5: next tab")
check("menu_nav", sts[98]["page"] == sts[78]["page"], "button 4: previous tab")
check("menu_nav", sts[115]["menu"] == 0, "B did not go back")
check("menu_nav", sts[155]["menu"] == 0, "L did not go back")
check("menu_nav", sts[195]["menu"] == 0, "A on Resume")
check("menu_nav", sts[235]["menu"] == 0, "K on Resume")

# 6. quit: Start held + button 4, both players, in the game and in the menu; the NVRAM is written
for name, keys in [("quit1", [f"20:{S1}:d", f"40:{D}:d"]), ("quit2", [f"20:{S2}:d", f"40:{N}:d"]),
                   ("quit_menu", open_menu + [f"40:{S1}:d", f"45:{D}:d"])]:
    rc, ins, sts, last, d = run(name, keys, 200)
    check(name, rc == 0 and last < 60, f"rc={rc}, still running at pass {last}")
    check(name, os.path.exists(os.path.join(d, "nbajam_recomp.ini")), "settings not saved")

# 7. the four cabinet paths from the launcher: choose the game with A, menu, back to the launcher, Quit
# (pause menu GAME page, from the bottom: ... back to launcher, quit)
rc, ins, sts, last, _ = run("launcher_start", tap(20, A) + tap(40, S1, 20), 100, game=False)
check("launcher_start", sts[35]["screen"] == 4 and any("S" in v[0] for v in ins.values()), "A did not start a game / Start not given")
rc, ins, sts, last, _ = run("launcher_select", tap(20, S1) + tap(30, I) + tap(40, S2) + tap(50, SEL2), 70, game=False)
check("launcher_select", sts[65]["screen"] == 0 and sts[65]["sel"] == sts[15]["sel"], "Start/Select did something in the launcher")
rc, ins, sts, last, _ = run("menu_quit", open_menu + tap(40, UP) + tap(50, A), 120)
check("menu_quit", rc == 0 and last < 70, f"Quit entry: rc={rc}, pass {last}")
rc, ins, sts, last, _ = run("menu_launcher", [f"5:{A}:d", f"8:{A}:u"] + open_menu + tap(40, UP) + tap(50, UP) + tap(60, A), 90, game=False)
check("menu_launcher", sts[80]["screen"] == 0, "back to launcher")
rc, ins, sts, last, _ = run("launcher_quit", tap(20, B) + tap(30, A), 80, game=False)
check("launcher_quit", rc == 0 and last < 50, f"B then A in the launcher: rc={rc}, pass {last}")

print("buttons test FAILED (%d)" % len(fails) if fails else "buttons test OK")
sys.exit(1 if fails else 0)
