# Contributing to Vise Forge

Documentation, translations, synthetic fixtures, usability reports and testing are welcome alongside code changes. You can start without programming or reverse-engineering experience.

## Find and coordinate work

1. Read the [roadmap](ROADMAP.md) and check [open issues](https://github.com/zexrox/vise-forge/issues), [P0 issues](https://github.com/zexrox/vise-forge/issues?q=is%3Aissue%20is%3Aopen%20label%3A%22priority%3A%20P0%22) and [good first issues](https://github.com/zexrox/vise-forge/issues?q=is%3Aissue%20is%3Aopen%20label%3A%22good%20first%20issue%22). P0 is the immediate focus.
2. Before starting, check for an existing assignee, claim comment or linked PR. Comment on the issue with the part you want to take and your approach. Assignment is optional and requires your agreement.
3. Discuss larger changes on their tracking issue before implementation. Use Discord's **#💻・dev-discussion** channel for coordination and summarize decisions on GitHub Issues, where priorities and task status are tracked. Cross-link work in the [companion repository](https://github.com/zexrox/vehicle-forge/issues).

## Set up and test

Install Git, CMake, the Visual Studio C++20 toolchain and the Windows SDK. Follow the [build guide](docs/BUILD.md) to prepare the [verified external headers](docs/EXTERNAL_NATIVE_INPUTS.md) and run `./tools/Build.ps1` for the portable tests. The full suite uses matching local profiles. For a companion runtime change, run the ABI smoke test documented in the build guide.

Use original synthetic fixtures for portable checks. For compatibility reports, include the exact versions, runner fingerprint or pairing status where relevant, Startup ABI, title build, repro steps and sanitized logs. Separate offline checks from native results. Report sensitive defects through [private disclosure](SECURITY.md).

## Submit a pull request

Fork this repository on GitHub, create a topic branch from the current `vise-forge` branch and open a PR against `vise-forge`. No collaborator invitation is needed to submit issues or pull requests. First-time contributor workflow runs may require maintainer approval. The normal merge process requires a review, passing Windows checks and resolved conversations. Keep the change focused, use existing code where practical and cover the affected behavior with a regression check. Link the issue, describe user-visible behavior and list exact test commands, results and gaps. Share a rollback plan for format or ABI changes. Review your staged diff before submitting and address Windows CI results or review feedback.

AI-assisted contributions are welcome. Review and understand the entire change, verify any generated claims, and test the behavior before submitting. Be ready to explain your implementation and its trade-offs.

Contribute only code and assets you have rights to submit under this repository's [MIT license](LICENSE). Preserve upstream notices and attribute adapted code. Keep proprietary game resources, extracted data, private paths, credentials and generated binaries out of commits, screenshots and logs.

## Alpha contributions

Start from the current default branch. Keep runner discovery separate from execution and preserve prior profiles. Include a small synthetic regression for the behavior you change. Explain how to reproduce it and which native checks remain open. See [the build guide](docs/BUILD.md) and [security policy](SECURITY.md).
