"""Print the locked sizes first. Pass --fetch to populate the offline CMake cache."""
import argparse
import hashlib
import json
from pathlib import Path
from urllib.request import urlopen

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument("--fetch", action="store_true")
args = parser.parse_args()
rows = json.loads((root / "cmake/dependencies.json").read_text()).values()
for row in rows:
    print(f"{row['file']}  {row['size']:,} bytes", flush=True)
if args.fetch:
    directory = root / "downloads"
    directory.mkdir(exist_ok=True)
    for row in rows:
        target = directory / row["file"]
        if target.exists() and hashlib.sha256(target.read_bytes()).hexdigest() == row["sha256"]:
            continue
        if row["size"] > 200_000_000:
            raise SystemExit("Explicit approval required for " + row["file"])
        with urlopen(row["url"], timeout=120) as response:
            data = response.read(row["size"] + 1)
        if len(data) != row["size"] or hashlib.sha256(data).hexdigest() != row["sha256"]:
            raise SystemExit("Size or digest mismatch for " + row["file"])
        temporary = target.with_suffix(".part")
        temporary.write_bytes(data)
        temporary.replace(target)

