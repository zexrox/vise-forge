"""Benchmark synthetic add-on lists in the Windows offline menu test host."""

import argparse
import csv
import math
from pathlib import Path
import statistics
import subprocess
import sys
import tempfile


def cases(rows):
    # Specify the current boundary independently of the reader. A policy change
    # should trigger review of this baseline, never a timing-based test failure.
    for size in (0, 1, 10, 50, 100, 255, 256, 257, 500, 1000):
        notice = "Add-on list empty" if not size else ""
        yield str(size), rows[:size], rows[:min(size, 256)], notice
    yield "duplicate", [rows[0]] + rows[:256], [rows[0]] + rows[:255], ""
    yield "invalid-first", ["bad"] * 744 + rows[:256], rows[:256], "Some add-ons skipped"
    yield "invalid-last", rows[:256] + ["bad"] * 744, rows[:256], ""


def run(exe, root, mode):
    return subprocess.check_output(
        [exe, "--benchmark-addons", mode], cwd=root, timeout=30, text=True,
        encoding="ascii"
    ).splitlines()


def sample(exe, root, mode, expected, context):
    try:
        metrics, *observed = run(exe, root, mode)
        ns, peak = map(int, metrics.split())
    except (ValueError, subprocess.SubprocessError) as error:
        raise ValueError(f"{context}: invalid worker result") from error
    if ns < 0 or peak <= 0:
        raise ValueError(f"{context}: invalid duration or peak memory: {metrics}")
    if observed != expected:
        raise ValueError(f"{context}: unexpected IDs, action order or warning")
    return ns / 1000, peak


def write_index(index, lines):
    index.write_bytes("".join(line + "\n" for line in lines).encode("ascii"))


def checked_fixtures(exe, root, index):
    rows = run(exe, root, "fixtures")
    if len(rows) != 1000:
        raise ValueError("Expected 1,000 synthetic vehicles")
    for i, line in enumerate(rows):
        if not line.endswith(f"\tSynthetic car {i:04d}"):
            raise ValueError(f"Unexpected synthetic vehicle name in row {i + 1}")
    # The capped reader never reaches the tail of a large valid list. Check
    # every ID, hash and name in separate batches before collecting samples.
    for start in range(0, len(rows), 256):
        batch = rows[start:start + 256]
        ids = [f"bench_{i:04d}" for i in range(start, start + len(batch))]
        write_index(index, batch)
        sample(exe, root, "parse", ids, f"fixture rows {start + 1}-{start + len(batch)}")
    return rows


def benchmark(exe, repeats, root):
    index = root / "VehicleForge" / "addons.tsv"
    index.parent.mkdir()
    rows = checked_fixtures(exe, root, index)
    for case, lines, accepted, notice in cases(rows):
        write_index(index, lines)
        ids = [line.split("\t")[0] for line in accepted]
        actions = []
        # Upstream 0.9.10 renders the most recent row per id in display order.
        latest = {line.split("\t")[0]: line for line in accepted}
        for line in sorted(latest.values(), key=lambda row: (row.split("\t")[2].lower(), row.split("\t")[0])):
            model, _, name = line.split("\t")
            actions.extend((f"{model}\t{name} / Spawn", f"{model}\t{name} / Spawn and enter",
                            f"{model}\tCheck registration / {name}"))
        page = ([f"INFO {notice}"] if notice else []) + actions
        if accepted:
            page.append("DELETE")
        for mode in ("parse", "first", "cached"):
            times, peaks = [], []
            expected = ids if mode == "parse" else page
            for number in range(1, repeats + 1):
                us, peak = sample(exe, root, mode, expected, f"{case} {mode} sample {number}")
                times.append(us)
                peaks.append(peak)
            yield (case, len(lines), len(ids), len(set(ids)), len(actions), mode,
                   repeats, round(statistics.median(times), 2),
                   round(sorted(times)[math.ceil(0.95 * repeats) - 1], 2),
                   statistics.median(peaks), max(peaks))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe", type=Path, help="path to vise_menu_ui_tests.exe")
    parser.add_argument("--repeats", type=int, default=21, help="fresh processes per case and phase")
    args = parser.parse_args()
    if args.repeats < 1:
        parser.error("--repeats must be positive")
    with tempfile.TemporaryDirectory(prefix="vise-bench-") as folder:
        results = list(benchmark(args.exe.resolve(strict=True), args.repeats, Path(folder)))
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow(("case", "input_rows", "accepted", "unique_ids", "addon_actions",
                     "phase", "runs", "median_us", "p95_us", "median_peak_KiB", "max_peak_KiB"))
    writer.writerows(results)


if __name__ == "__main__":
    main()
