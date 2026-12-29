# Contract S3: First golden test

Phase 0, week 2. Risk: low to medium, because it adds tooling and tests and changes no code that runs on a phone. Implementation: Opus at high effort. Review: the main session reads every line and reruns the gates from a fresh clone. The owner does not have to read the code, because nothing changes in the audio callback, the DSP, the JNI code or a Set format. The owner approves the merge.

## Context

The plan item is "W2 First golden test": the desktop host renders a fixed pattern that CI compares with a golden file, with RealtimeSanitizer on the callback. Its gate is that CI fails when the render or a real-time rule breaks.

This contract comes before "Pads and voices". The plan asks that golden renders and RealtimeSanitizer pass for every change to the audio callback, the DSP voices and the lock-free queues, so both checks must exist before the first voice code is written. The engine can only play the test tone today, so the fixed pattern is a pattern of tone switches. Later contracts add patterns as the engine grows.

Decisions that are already fixed and must not be reopened here:

- The host is a new module in `host/`. It is C++20 with no Android code. It uses the engine through `add_subdirectory`, and never copies engine files.
- It adds no library. doctest is already a dependency. Audio files are read and written by a small reader and writer of our own.
- The comparison uses a tolerance. It is never byte for byte, because the engine calls `std::sin` and the maths libraries of different platforms round differently.
- RealtimeSanitizer runs in CI only. The GitHub runner image `ubuntu-26.04` ships Clang 20, 21 and 22, and the image `ubuntu-24.04` stops at Clang 18, which has no RealtimeSanitizer. The runtime library is in the Ubuntu package `libclang-rt-22-dev`, which the image may lack, so the job installs it from the Ubuntu archive. No other package source is used. These facts were checked on 2026-12-29 against the runner image readmes, the image build scripts and packages.ubuntu.com.

## Scope

Deliver a branch that contains exactly the following.

### 1. The host module, in `host/`

- A CMake project of its own with the presets `dev`, `asan-ubsan` and `rtsan`, built into `host/build/<preset>`. The first two mirror the engine's presets. Warnings are errors with `-Wall -Wextra -Wpedantic -Werror`.
- It adds the engine with `add_subdirectory(../engine ...)`. The engine's own tests stay off in this build.
- A small static library with three parts, each with a header:
  - **Pattern.** `renderTonePattern()` returns the interleaved stereo samples of the fixed pattern in section 2. It allocates its buffer before rendering.
  - **WAV.** A writer and a reader for one layout only, described in section 3.
  - **Compare.** A function that takes two renders and a tolerance and reports whether they match, the largest absolute difference and the index of the sample where it occurs. Two renders match when their sample rates, channel counts and lengths are equal and no sample differs by more than the tolerance.
- A command-line program `padsketch_host` with two commands:
  - `padsketch_host render <out.wav>` renders the pattern and writes it.
  - `padsketch_host check <golden.wav>` renders the pattern, compares it with the file and prints one line with the result, the largest difference and its sample index. It exits with 0 on a match, with 1 on a mismatch or an unreadable file, and with 2 on a usage error.
- The tolerance is 1.0e-6 as an absolute difference per sample. It is one named constant.

### 2. The fixed pattern

- Sample rate 48000 Hz, stereo, blocks of 192 frames, 33 blocks, so 6336 frames.
- `Engine::prepare(48000.0, 192)` once, then one `Engine::process` call per block.
- The tone is switched with `setToneEnabled` between blocks: on before block 0, off before block 10, on before block 11 and off before block 22. The second switch-on falls inside a fade-out, and the render ends with silence.
- The function that renders one block is the stand-in for the audio callback. It makes exactly one call to `Engine::process` and nothing else, and it carries the attribute of section 4. `setToneEnabled` is called outside it, as the app does from the main thread.

### 3. The golden file

- `host/golden/tone-pattern.wav`: a RIFF WAVE file with 32-bit IEEE float samples (format tag 3), 2 channels, 48000 Hz, little-endian. The layout is exactly: the RIFF header, a `fmt ` chunk of 18 bytes with an extension size of 0, a `fact` chunk with the frame count, and the `data` chunk. Nothing follows the data.
- The writer produces exactly this layout, written byte by byte so that it does not depend on the byte order of the host. The reader accepts exactly this layout and rejects everything else with an error, never with a crash and never by reading past the end of its input. It checks every size field against the real length before it uses it.
- Generate the file once with `padsketch_host render` from the `dev` build on the local machine. Committing it is part of this contract.
- `host/golden/README.md` says what the file is, which command made it, on which date, from which commit, and with which compiler, operating system and processor architecture. It says that the file is under the project licence, that it is regenerated by hand only, and that a change to it needs a contract that asks for it.
- A `.gitattributes` file at the repository root marks `*.wav` as binary.

### 4. RealtimeSanitizer

- A macro in the host code expands to `[[clang::nonblocking]]` when `__has_cpp_attribute(clang::nonblocking)` is true, and to nothing otherwise. The function that renders one block carries it. gcc 13 and clang 18 must still build without warnings.
- The preset `rtsan` compiles and links with `-fsanitize=realtime`. In this preset the build fails with a clear message if the attribute is not available, so that the check cannot pass by doing nothing.
- A second small program in `host/tests/` calls `malloc` and `free` inside a function with the attribute, in a way that the compiler cannot remove. It is the planted violation. In the `rtsan` preset a test runs it and passes only if the program exits with a failure and its output names RealtimeSanitizer. In the other presets the test is not registered.
- Read the RealtimeSanitizer documentation at <https://clang.llvm.org/docs/RealtimeSanitizer.html> before you write this part. Do not write its flags, attributes or options from memory.

### 5. Tests, in `host/tests/`

Unit tests with doctest, fetched with the same pinned tag and hash as in `engine/tests/CMakeLists.txt`. Say in a comment that the two places must stay in step. They cover at least:

- A render written and read back is identical, bit for bit.
- The reader rejects a truncated file, a wrong chunk order, a wrong format tag, a wrong channel count, size fields that do not match the length, and an empty input.
- Compare accepts two identical renders, accepts a difference just below the tolerance, and rejects a difference just above it, a different length, a different sample rate and a different channel count.
- The pattern has 6336 frames, both channels are equal, the first frame is exactly zero, and the frames after the last fade-out are exactly zero.
- The perturbed render: the pattern scaled by 1.001 does not match the committed golden file. This shows that the check can fail.

One more test runs `padsketch_host check` on the committed golden file. It runs in every preset, so the golden check also runs under AddressSanitizer, UndefinedBehaviorSanitizer and RealtimeSanitizer.

### 6. CI

Add one job with a matrix to `.github/workflows/ci.yml`, next to the engine job and in the same style:

| Preset | Compiler | Runner |
| --- | --- | --- |
| `dev` | `g++-13` | `ubuntu-24.04` |
| `dev` | `clang++-18` | `ubuntu-24.04` |
| `asan-ubsan` | `g++-13` | `ubuntu-24.04` |
| `rtsan` | `clang++-22` | `ubuntu-26.04` |

- The `rtsan` entry first installs `libclang-rt-22-dev` with `apt-get` from the Ubuntu archive that the image already uses. Add no package source and no download script.
- The log of every entry must show the line that `padsketch_host check` prints, with the largest difference.
- The existing jobs stay as they are.

### 7. Docs

- `README.md`: a row for `host/` in the table of paths, and a short section on how to build the host, run the golden check and regenerate the golden file.
- `AGENTS.md`: the build and test commands for the host, a line in the definition of done that the host builds without warnings and its tests pass, and the rule that a golden file is never regenerated to make a test pass.
- `THIRD_PARTY.md`: the doctest row names the host tests as well. Add a row for Clang 22 with its runtime package from Ubuntu 26.04, used only by the `rtsan` CI job, with its licence and the page where the version was checked.
- `docs/decision-log.md`: rows for the fixed decisions above and for every choice you make where this contract leaves one open.
- `.gitignore`: `host/build/`.

## Non-goals

- No change in `engine/` or in `app/`. The engine and the app keep their versions.
- No attribute on `Engine::process` itself and no RealtimeSanitizer run of the app's real callback. Both are for a later contract.
- No pattern other than the tone pattern, and no second golden file.
- No library for audio files, no Git LFS and no resampling or format conversion.
- No engine unit tests under RealtimeSanitizer.
- No change to the hygiene job or to the scripts in `scripts/`.

## Constraints

- Every new source file starts with the SPDX line. Docs and comments are in plain English with no em dashes. No Ableton marks in names.
- The local machine is a Mac with Apple clang 21 and with CMake 3.31.5 and Ninja from the Android SDK. It has no gcc 13 and no clang 18, and Apple clang rejects `-fsanitize=realtime`. So the `rtsan` preset, the planted violation and the builds with gcc 13 and clang 18 are verified only by CI, after the hand-back. Keep that part small, write it from the documentation, and list it as not verified.
- Do not install software, and do not pull container images.
- Commits are small and use Conventional Commits messages.

## Gate

1. Local, with Apple clang: in `host/`, `cmake --fresh --preset dev`, `cmake --build --preset dev` and `ctest --preset dev` pass. The same three commands pass with the preset `asan-ubsan`.
2. Local: `git diff --stat` against the commit that added this contract shows no change under `engine/`, `app/`, `scripts/` or `docs/contracts/`.
3. Local: `scripts/check-spdx-headers.sh` passes.
4. Local, with nothing committed and everything reverted afterwards: with `kTonePeak` changed from 0.25 to 0.2501 in `engine/include/padsketch/engine.h`, `padsketch_host check host/golden/tone-pattern.wav` exits with 1. With the change reverted it exits with 0.
5. Local: a fresh `git clone` of the branch into a temporary directory reproduces gates 1 to 3.
6. CI, run by the main session after the push: all jobs are green, the old ones and the four new ones. The log of the `rtsan` entry shows that the golden check passed and that the planted violation was reported.
7. The main session records the largest difference that each CI entry printed. If any is above 1.0e-7, it stops and decides with the owner whether the tolerance still fits.

Gates 6 and 7 are outside the hand-back. List them as not verified. If the `rtsan` entry fails in CI, the main session sends the log back, and that counts as a failed attempt.

## Evidence

Attach all of this to the hand-back:

- The branch name and the commit list.
- The exact commands run for gates 1 to 5 with the last lines of their output, including the line that `padsketch_host check` prints.
- The size and the SHA-256 of the golden file, and the text of `host/golden/README.md`.
- The lines of the RealtimeSanitizer documentation that the code relies on.
- The new rows in `THIRD_PARTY.md` and in `docs/decision-log.md`.
- A list of everything that was not verified locally. The builds with gcc 13 and clang 18, the `rtsan` preset, the planted violation and the CI run are expected to be on it.
- Any deviation from this contract, with the reason.

## Escalation

Stop and report, without working around the problem, when a step fails twice, when a decision is needed that this contract does not make, when the golden check cannot pass within the tolerance on the local machine, or when finishing would need a new dependency or a package source other than the Ubuntu archive.

## Remote

`origin` is `github.com/arcayne/padsketch`. Pull requests 1 and 2 are merged.

Work on the local branch `s3-first-golden-test`, on top of the commit that adds this contract. Do not push, fetch, rebase or open a pull request, do not change any other branch, and do not change this contract.

The main session pushes the branch, opens a draft pull request and sends back the CI results if anything fails there. It does both only when the owner says so.
