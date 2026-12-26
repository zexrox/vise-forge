"""Prepare the pinned VISE profiles from an authorized local Git checkout."""
import argparse
import hashlib
import os
import shutil
from pathlib import Path
import subprocess
import tempfile

REV = "331c34c436040ece900668ce9da5e3d89cd6210f"

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checkout", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as output:
        for name in ("1.0.2.1.json", "natives.1.0.2.1.json"):
            blob = subprocess.check_output(
                ["git", "--no-replace-objects", "cat-file", "blob", f"{REV}:profiles/{name}"],
                cwd=args.checkout, env=dict(os.environ, GIT_NO_LAZY_FETCH="1"))
            data = blob.replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")
            (Path(output) / name).write_bytes(data)
            print(name, hashlib.sha256(data).hexdigest())
        subprocess.run([shutil.which("pwsh.exe") or "powershell.exe", "-NoProfile", "-NonInteractive", "-File",
                        str(Path(__file__).with_name("Prepare-Profiles.ps1").resolve()),
                        "-Source", output], check=True)

if __name__ == "__main__":
    main()

