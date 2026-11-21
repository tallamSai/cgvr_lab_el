"""Read a completed game profile. All rates use the full retained trace."""

import argparse
import csv
import gzip
import json
import math
import re
from pathlib import Path
from statistics import fmean


def summarize(log_file):
    path = Path(log_file)
    if path.suffix == ".log":
        log = path.read_text(encoding="utf-8-sig")
        match = re.search(r"^trace=(.+)$", log, re.MULTILINE)
        if match is None:
            raise ValueError(f"No completed profile in {path}")
        path = Path(match[1].strip())

    opener = gzip.open if path.suffix == ".gz" else open
    with opener(path, "rt", newline="", encoding="utf-8") as handle:
        frames = [
            {key: float(value) for key, value in row.items()}
            for row in csv.DictReader(handle)
        ]
    if not frames:
        raise ValueError(f"Empty frame trace: {path}")

    def metrics(column):
        values = sorted((row[column] for row in frames), reverse=True)
        if not all(math.isfinite(value) and value > 0 for value in values):
            raise ValueError(f"Invalid frame interval in {column}")
        tail = math.ceil(len(values) / 100)
        return {
            "avg_fps": 1000 / fmean(values),
            "low": 1000 / fmean(values[:tail]),
            "p99_ms": values[len(values) // 100],
            "worst": values[:10],
            "seconds": math.fsum(values) / 1000,
        }

    return {
        "trace": str(path),
        "count": len(frames),
        "frame": metrics("frame_ms"),
        "swap_return": metrics("present_return_ms"),
        "longest_swap": max(row["swap_ms"] for row in frames),
        "longest_scene_cpu": max(row["scene_cpu_ms"] for row in frames),
        "longest_wait": max(row["limiter_ms"] for row in frames),
    }


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "input", type=Path, help="A game log, a trace CSV, or a gzip-compressed trace"
    )
    print(json.dumps(summarize(parser.parse_args().input), indent=2))
