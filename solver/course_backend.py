"""Python process adapter for the original course battle ruleset."""

import json
from pathlib import Path
import subprocess


class CourseBackend:
    def __init__(self, executable):
        self.executable = Path(executable).resolve()

    def _run(self, args):
        completed = subprocess.run(
            [str(self.executable), *map(str, args)], capture_output=True,
            text=True, encoding="utf-8", check=False,
        )
        if completed.returncode:
            raise RuntimeError(completed.stderr.strip() or f"exit {completed.returncode}")
        return [json.loads(line) for line in completed.stdout.splitlines()]

    def solve(self, seed, recording, max_nodes=100000):
        """Search from the named seed and save a verified winning recording."""
        return self._run(["solve", "--seed", seed, "--out", recording,
                          "--max-nodes", max_nodes])[0]

    def replay(self, recording):
        """Reopen a recording in a fresh process and verify all transitions."""
        return self._run(["replay", recording])[0]

    def trace(self, recording):
        """Return the verified move records, including each resulting fingerprint."""
        return self._run(["replay", recording, "--trace"])[:-1]
