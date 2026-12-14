"""Play a Solver recording through the chapter window and compare every saved state."""
import argparse
import os
from pathlib import Path
import re
import subprocess
import tempfile

from game_window import game_window


def choose_road(w, column):
    """Choose by backend column across the pages of actual 3D signs."""
    for _ in range(3):
        match = re.search(rf" e{column}=(\d+),(\d+)", w.read())
        if match:
            x, y = map(int, match.groups())
            ground = re.search(rf" r{column}=(\d+),(\d+)", w.read())
            assert ground, f"No selectable 3D entrance below road {column}: {w.read()}"
            w.click(*map(int, ground.groups()))
            w.observe([f"route={column}"])
            return w.click(x, y)
        w.click(109, 23)
    raise AssertionError(f"Missing road to column {column}: {w.read()}")


def check_compact_card_art(evidence, state):
    if not evidence:
        return
    from PIL import Image
    fan = re.search(r" h0=(\d+) spacing=(\d+)", state)
    assert fan, state
    with Image.open(evidence / "battle.png") as image:
        scale = min(image.width / 640, image.height / 360)
        left = (image.width - 640 * scale) / 2
        bottom = (image.height + 360 * scale) / 2
        # The art occupies the middle of each miniature, away from text and borders.
        for i in range(2):
            x = int(fan[1]) + i * int(fan[2])
            area = (int(left + (x - 10) * scale), int(bottom - 40 * scale),
                    int(left + (x + 10) * scale), int(bottom - 24 * scale))
            chips = {tuple(v // 32 for v in rgb)
                     for rgb in image.crop(area).convert("RGB").getdata()}
            assert len(chips) > 4, f"Card {i + 1} has no visible artwork on its compact face"


def run(game, region, seed, evidence):
    with tempfile.TemporaryDirectory(prefix="deck-gui-") as work:
        base = Path(work)
        env = dict(os.environ, LOCALAPPDATA=work)
        recording = base / "winning.act1"
        solver = game.with_name("deck_act1.exe")
        subprocess.run([solver, "solve", str(seed), "auto", recording], check=True)
        control = recording.read_text().splitlines()
        assert int(control[0].split()[3]) == ["grove", "docks"].index(region), "Seed generates a different starting region"
        steps = [tuple(map(int, line.split())) for line in control[1:-1]]
        save = base / "DeckAdventure" / "campaign-v2.save"
        with game_window(game, evidence, ["--gui-test","--classic-map"], env=env) as w:
            w.observe(["ACT1 MENU"])
            if region == "grove":
                w.click(320, 87)
                w.observe(["page=3"])
                w.click(425, 177)  # Display the hand count.
                w.click(367, 300)  # Audio tab.
                w.click(425, 224)  # Mute the menu.
                preferences = (base / "DeckAdventure" / "menu.cfg").read_text().split()
                assert preferences[2] == "1" and preferences[6] == "0"
                w.key(27)
                w.click(320, 108)
                w.observe(["page=4"])
                w.key(27)
                w.click(50, 335)
                w.observe(["page=5"])
                w.click(320, 173)
                w.observe(["page=0"])
                w.key(13)
                w.key(13)
                w.key(13)
                w.observe(["ACT1 NEOW"])
                second_slot = base / "DeckAdventure" / "campaign-v2-slot2.save"
                assert second_slot.exists() and not save.exists()
                w.key(27)
                w.click(50, 335)
                w.click(320, 230)
                w.observe(["page=0", "floor=0"])
            w.screenshot("menu")
            w.click(320, 129)
            w.observe(["page=1"])
            w.click(149, 203)
            w.observe(["page=2"])
            w.click(150, 87)
            w.observe(["page=2", "asc=1"])
            w.click(22, 87)
            w.observe(["page=2", "asc=0"])
            if seed != 42:
                w.click(81, 339)
                for digit in str(seed):
                    w.key(ord(digit))
                w.key(13)
            w.screenshot("prepare")
            w.click(550, 26)
            w.observe(["NEOW"])
            initial = save.read_text().splitlines()
            assert initial[0] == control[0], initial
            w.click(475, 343)
            w.observe(["ACT1 DECK"])
            w.click(247, 297)
            w.screenshot("relic")
            w.key(ord("D"))
            w.observe(["NEOW"])
            w.click(381, 276 - 46 - 52 * steps[0][1] + 22)
            w.observe(["ACT1 MAP"])
            assert save.read_text().splitlines()[-2] == control[1]
            w.screenshot("map")
            before_inspection = save.read_bytes()
            w.click(71, 317)
            w.observe(["ACT1 DECK"])
            w.key(ord("I"))
            w.observe(["ACT1 MAP"])
            assert save.read_bytes() == before_inspection, "Inspecting the boss chose a route"
            _, column, _, _ = steps[1]
            choose_road(w, column)
            w.observe(["ACT1 FIGHT"])
            assert save.read_text().splitlines()[-2] == control[2]
            w.screenshot("battle")
            check_compact_card_art(evidence, w.read())
            preserved = save.read_bytes()
            w.key(ord("L"))
            w.observe(["panel=6"])
            w.key(ord("L"))
            w.key(ord("V"))
            assert save.read_bytes() == preserved, "Viewing the log or skipping animation changed the run"
            w.click(526, 342)
            w.observe(["panel=2"])
            w.screenshot("combat-map")
            w.key(49)
            w.observe(["panel=2", "turn=1"])
            w.key(ord("M"))
            w.click(568, 342)
            w.observe(["pile=deck"])
            w.key(ord("D"))
            w.click(612, 342)
            w.observe(["panel=1"])
            w.screenshot("combat-pause")
            w.click(320, 155)
            w.observe(["panel=4"])
            w.click(320, 222)
            manual_save = save.read_bytes()
            w.key(27)
            w.key(27)
            w.key(32)
            assert manual_save != save.read_bytes()
            w.key(27)
            w.click(320, 155)
            w.click(320, 181)
            assert "panel=" not in w.read() and manual_save == save.read_bytes()
            saved_before_piles = save.read_bytes()
            w.click(550, 48)
            w.observe(["pile=draw count=5" if seed == 42 else "pile=draw count="])
            w.screenshot("draw-pile")
            w.click(220, 308)
            w.observe(["pile=discard count=0"])
            w.key(32)
            w.observe(["pile=discard count=0", "turn=1"])
            w.key(27)
            assert "pile=" not in w.read() and save.read_bytes() == saved_before_piles
            w.key(ord("I"))
            w.observe(["ACT1 DECK"])
            w.key(ord("I"))
            w.observe(["ACT1 FIGHT"])
            if region == "grove":
                saved = save.read_bytes()
                w.key(27)
                w.observe(["panel=1"])
                w.click(320, 90)
                w.observe(["ACT1 MENU"])
                w.key(ord("S"))
                w.observe(["replay="])
                w.key(ord("P"))
                for _ in range(len(steps) + 1):
                    if "ACT1 WON" in w.read():
                        break
                    w.key(32)
                w.observe(["ACT1 WON", f"replay={len(steps)}/{len(steps)}"])
                assert save.read_bytes() == saved, "Watching a win overwrote the live run"
                w.key(27)
                w.key(ord("C"))
                w.observe(["ACT1 FIGHT", "floor=2"])
        # Closing the actual game and restarting must preserve this exact fight.
        with game_window(game, evidence, ["--gui-test","--classic-map"], env=env) as w:
            w.observe(["ACT1 MENU"])
            w.click(320, 146)
            w.observe(["ACT1 FIGHT", "floor=2"])
            captured = set()
            later_save = after_reward = None
            for step, (kind, index, target, _) in enumerate(steps[2:], start=3):
                state = w.read()
                screen = state.split("ACT1 ")[1].split()[0]
                floor = int(re.search(r"floor=(\d+)", state)[1])
                if later_save is None and floor >= 20 and screen == "FIGHT":
                    later_save = (save.read_bytes(), floor)
                if screen in {"EVENT", "REWARD", "REST", "SHOP", "TREASURE"} and screen not in captured:
                    w.screenshot(screen.lower())
                    captured.add(screen)
                if floor in (17, 33, 48) and f"boss{floor}" not in captured:
                    w.screenshot(f"boss{floor}")
                    captured.add(f"boss{floor}")
                if kind == 1 and screen in {"REST", "SHOP", "TREASURE"} and "browsing=1" not in state:
                    # Click the model itself, then exercise the original mouse and keyboard options.
                    w.click(198,204 if screen=="SHOP" else 184)
                    w.observe(["browsing=1"])
                    if screen+"-open" not in captured:
                        w.screenshot(screen.lower()+"-open")
                        captured.add(screen+"-open")
                if kind == 0:
                    choose_road(w, index)
                elif kind == 1:
                    if index >= 6:
                        for _ in range(index // 6):
                            w.click(415, 40)
                    if screen == "REWARD":
                        if "checked_reward" not in captured:
                            w.click(320, 206)
                            card_y = int(re.search(r"cardY=(\d+)", w.read())[1])
                            w.click(320, card_y)
                            w.observe(["reward=cards"])
                            w.key(27)
                            w.observe(["reward=list"])
                            captured.add("checked_reward")
                        w.key(13)
                        w.observe(["reward=cards"])
                        if index < 3:
                            w.click(196 + 124 * index, 160)
                        else:
                            w.click(320, 52)
                        w.observe(["reward=done"])
                        if after_reward is None:
                            after_reward = save.read_bytes()
                        w.click(566, 78)
                    elif screen == "SHOP":
                        slot = index % 6
                        w.click(320 + slot % 2 * 192, 238 - slot // 2 * 75)
                    else:
                        w.key(ord(str(index % 6 + 1)))
                elif kind == 2:
                    if target >= 0:
                        for _ in range(5):
                            if f"target={target} " in w.read():
                                break
                            w.key(9)
                        assert f"target={target} " in w.read(), (step, w.read())
                    if step == 3 and index < 5:
                        fan = re.search(r" h0=(\d+) spacing=(\d+)", state)
                        assert fan, state
                        after = w.click(int(fan[1]) + index * int(fan[2]), 30)
                        if "selected=" in after:
                            w.screenshot("card-detail")
                            assert save.read_text().splitlines()[-2] == control[step - 1]
                            point = re.search(rf" f{target}=(\d+),(\d+)", after)
                            assert point, f"Missing projected enemy {target}: {after}"
                            w.click(*map(int, point.groups()))
                    else:
                        w.key(ord(str((index + 1) % 10)))
                elif kind == 4:
                    if target >= 0:
                        for _ in range(5):
                            if f"target={target} " in w.read():
                                break
                            w.key(9)
                    w.key(ord("Q"))
                    w.key(ord(str(index + 1)))
                else:
                    w.key(32)
                actual = save.read_text().splitlines()[-2].split()
                assert actual[-1] == control[step].split()[-1], (step, actual, control[step], w.read())
            w.observe(["ACT1 WON", "floor=48"])
            w.screenshot("victory")
            assert (save.parent / (save.name + ".ascension")).read_text().strip() == "1"
        assert after_reward is not None
        save.write_bytes(after_reward)
        with game_window(game, evidence, ["--gui-test","--classic-map"], env=env) as w:
            w.observe(["ACT1 MENU"])
            w.key(ord("C"))
            w.observe(["ACT1 MAP"])
            assert save.read_bytes() == after_reward, "A collected reward changed on reload"
        assert later_save is not None
        save.write_bytes(later_save[0])
        with game_window(game, evidence, ["--gui-test","--classic-map"], env=env) as w:
            w.observe(["ACT1 MENU"])
            w.click(320, 146)
            w.observe(["ACT1 FIGHT", f"floor={later_save[1]}"])
            assert save.read_bytes() == later_save[0]
            print("GUI PASS", region, seed, len(steps), "steps, manual input, resume and victory")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("region", choices=["grove", "docks"])
    parser.add_argument("--seed", type=int)
    parser.add_argument("--evidence", type=Path)
    args = parser.parse_args()
    seed = args.seed if args.seed is not None else (42 if args.region == "grove" else 2)
    run(args.game.resolve(), args.region, seed, args.evidence)
