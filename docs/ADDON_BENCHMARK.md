# Vehicle Spawner offline benchmark

This baseline measures the installed add-on list and the first selection of Vehicle Spawner. It does not require a runner or any vehicle assets. The UI test executable still needs the [usual local build inputs](EXTERNAL_NATIVE_INPUTS.md).

## Reproduce

From the repository root in a Windows x64 developer shell, use the [Release build](BUILD.md) and Python 3.12. The script uses the standard library. The benchmark is opt-in and has no timing thresholds.

```powershell
./tools/Build.ps1
python tools/benchmark_addons.py ./build/plugins/vise-menu/Release/vise_menu_ui_tests.exe --repeats 21
```

Use `--repeats 1` for a quick correctness check. Before sampling, the driver checks all 1,000 synthetic names and runs the real reader on batches of up to 256 rows. This verifies IDs and hashes even for rows that larger fixtures leave unread. These checks are excluded from the CSV.

The worker counts Vehicle Spawner builds to distinguish first and repeat openings. After timing, it detaches the page builder so navigation cannot rebuild the measured page. The driver checks the installed section through the first built-in submenu, including action order, labels, notices and the shared delete action. Unexpected results, negative durations and nonpositive memory readings stop the run before CSV output. Revisit the expectations if the 256-entry policy changes.

A separate process generates synthetic IDs, model hashes and labels. The driver writes each list to a temporary profile. Each timed sample uses a fresh test process because the production menu caches the list for the session. The worker clears the startup manifest and road-inspection settings. No action is activated.

- **Parse** measures `forge_index::load`, including file access and row validation.
- **First** measures `MenuUi::nav_select` from a one-link parent into the real Vehicle Spawner, including the first index load, building the rows and preparing navigation. This already includes parsing.
- **Cached** opens the same submenu once, goes back and times the second selection.

Process launch, fixture creation, result checks, drawing and native streaming are outside the timing. Windows can cache the files. A fresh process does not imply a cold disk. Memory is the Windows process peak working set sampled just after the operation, including runtime overhead and any earlier work in that process. For a cached opening this includes the first opening. It cannot isolate the allocations of one function.

## Example measurements

Windows 10 x64, Ryzen 9 5900X, MSVC 19.44 Release, base `8a8e40a`. Times are microseconds. Each value is the median of 21 runs unless marked p95 (nearest rank). Peak columns give median process peaks in KiB for parsing and first open. The CSV also includes cached peaks, maximum peaks and p95 for each phase. Counts exclude the shared delete action, notices and built-in navigation.

| Fixture | Input rows | Accepted / distinct IDs | Add-on actions | Parse | First | First p95 | Cached | Peak KiB, parse / first |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 0 | 0 / 0 | 0 | 162 | 272 | 340 | 40 | 5544 / 5836 |
| 1 | 1 | 1 / 1 | 3 | 179 | 296 | 318 | 64 | 5576 / 5856 |
| 10 | 10 | 10 / 10 | 30 | 196 | 357 | 432 | 94 | 5576 / 5920 |
| 50 | 50 | 50 / 50 | 150 | 221 | 534 | 664 | 259 | 5576 / 6004 |
| 100 | 100 | 100 / 100 | 300 | 284 | 856 | 940 | 390 | 5588 / 6392 |
| 255 | 255 | 255 / 255 | 765 | 438 | 1606 | 1792 | 1149 | 5628 / 7876 |
| 256 | 256 | 256 / 256 | 768 | 432 | 1619 | 1985 | 1074 | 5628 / 7876 |
| 257 | 257 | 256 / 256 | 768 | 431 | 1553 | 1686 | 1111 | 5616 / 7864 |
| 500 | 500 | 256 / 256 | 768 | 431 | 1612 | 1774 | 1137 | 5616 / 7864 |
| 1000 | 1000 | 256 / 256 | 768 | 431 | 1604 | 1765 | 1116 | 5616 / 7864 |
| duplicate | 257 | 256 / 255 | 768 | 432 | 1665 | 2340 | 1125 | 5616 / 7864 |
| invalid-first | 1000 | 256 / 256 | 768 | 615 | 1770 | 2172 | 1124 | 5616 / 7872 |
| invalid-last | 1000 | 256 / 256 | 768 | 430 | 1606 | 1708 | 1126 | 5616 / 7864 |

## Observations and follow-up

- With valid input the reader stops at 256 accepted rows. Rows 257 through 1,000 produce no more actions or truncation notice. The roughly flat times beyond 256 describe that cap. They cannot predict the cost of displaying 1,000 vehicles.
- Prepending a copy of the first row to 256 valid entries uses two slots for the same model, leaving 255 distinct IDs. Consider a separate proposal for reporting truncation and defining how duplicates should be handled.
- With 744 malformed rows before 256 valid ones the menu shows **Some add-ons skipped**. Moving the malformed rows to the end leaves them unread and produces no warning. A second run confirmed the higher parsing cost with malformed rows first.
- At 256 entries, opening again still built 768 actions. Before raising the limit, profile row construction and navigation separately and measure rendering in a separate experiment. These results alone do not establish frame rate or in-game loading time.

## Independent integration check

The contributor benchmark was reproduced on the combined local review of PRs #16-#19, based on `942c635`, with Windows x64, MSVC 2022 Release and ImGui 1.91.6. Three runs per fixture and phase produced 117 timed samples, plus the 1,000-row fixture checks. All expected IDs, action counts, ordering and warnings matched. These are medians from the independent three-run check (microseconds; peak working set in KiB), not performance thresholds.

| Fixture | Accepted / distinct | Actions | Parse | First | Cached | Peak KiB, parse / first |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 256 | 256 / 256 | 768 | 336.4 | 954.9 | 544.9 | 6796 / 9020 |
| 1000 | 256 / 256 | 768 | 462.8 | 1004.5 | 462.5 | 6780 / 8960 |
| duplicate | 256 / 255 | 768 | 324.8 | 967.9 | 464.9 | 6784 / 9256 |
| invalid-first | 256 / 256 | 768 | 673.3 | 1350.1 | 445.0 | 6792 / 8960 |
| invalid-last | 256 / 256 | 768 | 330.6 | 892.4 | 441.2 | 6772 / 9112 |

The benchmark confirms current truncation behavior, including the duplicate slot and the invalid-row warning boundary. The 256-row capacity, native streaming and rendered responsiveness remain separate follow-up work.
