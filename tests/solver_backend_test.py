"""Run with python tests/solver_backend_test.py PATH_TO_DECK_SOLVER."""
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "solver"))
from course_backend import CourseBackend

EXECUTABLE = sys.argv.pop(1)


class CourseBackendTest(unittest.TestCase):
    def test_archived_seed42_win(self):
        sample = Path(__file__).with_name("solver_seed42.deckreplay")
        report = CourseBackend(EXECUTABLE).replay(sample)
        self.assertTrue(report["won"])
        self.assertEqual(report["seed"], "42")
        self.assertEqual(report["steps"], 9)

    def test_independent_processes_and_modified_recording(self):
        engine = CourseBackend(EXECUTABLE)
        with tempfile.TemporaryDirectory() as folder:
            replay = Path(folder, "逐步 战斗.deckreplay")
            found = engine.solve(42, replay)
            verified = engine.replay(replay)
            for field in ("won", "seed", "initial", "steps", "final"):
                self.assertEqual(found[field], verified[field], field)
            self.assertGreater(found["expanded"], 0)
            self.assertGreater(verified["steps"], 0)
            trace = engine.trace(replay)
            self.assertEqual(len(trace), found["steps"])
            self.assertEqual(trace[-1]["fingerprint"], found["final"])
            original = replay.read_bytes()
            with self.assertRaisesRegex(RuntimeError, "budget"):
                engine.solve(42, replay, max_nodes=0)
            self.assertEqual(replay.read_bytes(), original)

            lines = replay.read_text(encoding="ascii").splitlines()
            fields = lines[2].split()
            fields[-1] = "bad_fingerprint"
            lines[2] = " ".join(fields)
            replay.write_text("\n".join(lines) + "\n", encoding="ascii")
            with self.assertRaisesRegex(RuntimeError, "step 1: state fingerprint mismatch"):
                engine.replay(replay)


if __name__ == "__main__":
    unittest.main()
