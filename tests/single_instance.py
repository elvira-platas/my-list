"""Check simultaneous profiles, repeat launches and crash recovery with isolated data."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile
import time


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("lab_binary", type=Path)
parser.add_argument("stable_binary", type=Path)
args = parser.parse_args()
binaries = {
    "writer-todo-lab": args.lab_binary.resolve(),
    "writer-todo": args.stable_binary.resolve(),
}

with tempfile.TemporaryDirectory(prefix="my-list-instance-") as directory:
    root = Path(directory)
    env = dict(os.environ, XDG_DATA_HOME=str(root / "data"),
               XDG_CONFIG_HOME=str(root / "config"), QT_QPA_PLATFORM="offscreen")
    locks = {}
    originals = {}
    for index, profile in enumerate(binaries):
        folder = root / "data" / "Elvira" / profile
        folder.mkdir(parents=True)
        tasks = folder / "tasks.json"
        originals[tasks] = ('[{"html":"Keep %s safe","done":false}]' % profile).encode()
        settings = root / "config" / "Elvira" / (profile + ".conf")
        settings.parent.mkdir(parents=True, exist_ok=True)
        originals[settings] = f"[General]\nrowOpacity={20 + index * 50}\n".encode()
        locks[profile] = folder / "instance.lock"
    for path, data in originals.items():
        path.write_bytes(data)

    def start(profile):
        process = subprocess.Popen([str(binaries[profile])], env=env,
                                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            deadline = time.monotonic() + 5
            while time.monotonic() < deadline:
                assert process.poll() is None, f"{profile} exited during startup"
                lock = locks[profile]
                if lock.exists() and lock.read_text().splitlines()[:1] == [str(process.pid)]:
                    return process
                time.sleep(0.02)
            raise AssertionError(f"{profile} did not acquire its own lock")
        except BaseException:
            process.kill()
            process.wait()
            raise

    running = {}
    try:
        for profile in binaries:
            running[profile] = start(profile)
        # Both profiles must coexist, but a repeat launch of either stays blocked.
        for profile, binary in binaries.items():
            os.utime(locks[profile], (1, 1))
            second = subprocess.run([str(binary)], env=env, capture_output=True, timeout=5)
            assert second.returncode == 0, second.stderr
            assert b"already running" in second.stderr, second.stderr
            assert all(process.poll() is None for process in running.values()), "repeat launch stopped a profile"

        for profile in binaries:
            running[profile].kill()
            running[profile].wait()
            assert locks[profile].exists(), "crash must leave a stale lock"
            running[profile] = start(profile)
            assert all(process.poll() is None for process in running.values()), "recovery stopped a profile"

        for path, original in originals.items():
            assert path.read_bytes() == original, f"startup or recovery changed {path.name}"
    finally:
        for process in running.values():
            if process.poll() is None:
                process.kill()
            process.wait()

print("Profile isolation, single-instance and recovery checks passed")
