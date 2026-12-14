"""Exercise the fixed-seed training room with real mouse and keyboard input."""
import argparse
import json
import os
import re
from pathlib import Path
import sys
import tempfile
from game_window import game_window


def run(executable, evidence):
    with tempfile.TemporaryDirectory(prefix="deck-training-") as work, game_window(
        executable, evidence, ["--training", "--gui-test"], env=dict(os.environ, LOCALAPPDATA=work)
    ) as window:
        key, click, observe = window.key, window.click, window.observe
        read, screenshot, trace = window.read, window.screenshot, window.trace
        initial = observe(["手动", "玩家行动", "T1 HP 12 / FOE 18 / EN 2", "攻击5"])
        screenshot("01-opening")
        key(ord("L"))
        observe(["日志"])
        key(ord("L"))
        assert read() == initial
        click(28, 16)
        observe(["抽牌堆 3"])
        screenshot("draw-pile")
        click(221, 308)
        observe(["弃牌堆 0"])
        key(27)
        assert read() == initial
        click(274, 27)
        observe(["选择目标", "FOE 18 / EN 2"])
        screenshot("aim")
        key(27)
        assert read() == initial
        click(274, 27)
        target = re.search(r"pick=(\d+),(\d+)", read())
        assert target, read()
        click(*map(int, target.groups()))
        observe(["手动", "FOE 18 / EN 1", "防御4"])
        screenshot("02-poison-intent")
        after_play = read()
        click(70, 16)
        observe(["弃牌堆 1"])
        screenshot("discard-pile")
        click(529, 308)
        assert read() == after_play
        for code in ("2", " ", " ", "3", " ", " ", "2", " "):
            key(ord(code))
        observe(["手动", "胜利", "T3 HP 12 / FOE 0"])
        screenshot("03-manual-win")
        key(ord("R"))
        assert read() == initial
        key(ord("S"))
        observe(["回放 0/9", "T1 HP 12 / FOE 18 / EN 2", "攻击5"])
        for step in range(1, 10):
            key(32)
            observe([f"回放 {step}/9"])
        observe(["胜利", "T3 HP 12 / FOE 0"])
        screenshot("04-replay-win")
        key(ord("R"))
        assert read() == initial
        for _ in range(6):
            key(32)
        observe(["手动", "失败", "HP 0"])
        screenshot("05-manual-loss")
        key(ord("R"))
        assert read() == initial
        if evidence:
            (evidence / "gui-trace.json").write_text(
                json.dumps(trace, ensure_ascii=False, indent=2), encoding="utf-8"
            )
        print("GUI PASS: mouse play / dynamic intent / manual win and loss / "
              "9-step solver replay / identical restart")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("--evidence", type=Path)
    args = parser.parse_args()
    if sys.platform != "win32":
        parser.error("This GUI check requires a Windows desktop session.")
    run(args.game.resolve(), args.evidence)
