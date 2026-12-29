# Contract S1: Repository and CI

Phase 0, week 1. Risk: low to medium. Implementation: Opus at high effort. Review: main session, then the owner.

## Context

padsketch is the working name of an open-source Android music sketchpad, licensed GPL-3.0-or-later. It is a phone-first clip sketchpad with a native C++ engine, a Kotlin and Jetpack Compose UI, and Set export that opens in Ableton Live and on Ableton Move. The project is independent and is not affiliated with Ableton.

This contract creates the repository skeleton that every later contract builds on. It adds no audio, no DSP and no product features.

Decisions that are already fixed and must not be reopened here:

- Licence: GPL-3.0-or-later for all project code.
- Engine: custom C++20 core with no Android code in it. Third-party code in the engine must be permissively licensed (MIT, BSD, Apache-2.0, MPL-2.0, zlib, ISC). No third-party GPL code in `engine/`.
- UI: Kotlin and Jetpack Compose.
- Platform: minSdk 29, targetSdk 36, NDK r30, ABIs arm64-v8a and x86_64 only.
- Dependencies: no proprietary libraries. That rules out Google Play Services, Firebase, Crashlytics and Play Core.
- All native libraries must be aligned for 16 KB pages.

## Scope

Deliver a branch that builds and tests from a clean clone and contains exactly the following.

### 1. Repository hygiene

- `LICENSE`: the verbatim GPL-3.0 text. Fetch it from the SPDX license-list-data repository on GitHub. Never retype or reflow it.
- `README.md`: what the project is, its status (pre-alpha skeleton), how to build and test the engine and the app, the licence, the statement of independence from Ableton, and a short name and logo policy that asks forks to rename.
- `AGENTS.md`: the rules for coding agents. It must contain the real-time rules (no allocation, locks, I/O, JNI or logging on the audio thread), the exact build and test commands, the definition of done, the list of forbidden dependencies, and the contract workflow (one contract per pull request, small diffs, evidence attached).
- `CONTRIBUTING.md`: short. It says that outside contributions are paused until the contributor terms are decided, and how to report issues.
- `THIRD_PARTY.md`: one table row per dependency with name, version, licence, where it is used and the page where the version was verified.
- `docs/decision-log.md`: seeded with the fixed decisions listed above, each with a date.
- `docs/contracts/S1-repository-and-ci.md`: this contract, unchanged.
- `.gitignore` and `.editorconfig`.

### 2. `engine/`

- A CMake project (C++20) that builds a static library with no platform dependencies.
- A public header with `version()` and a minimal `Engine` class: `prepare(sampleRate, maxFrames)` and `process(float* interleavedStereoOut, int frames) noexcept`. For now `process` writes silence. It must not allocate, lock or throw.
- One unit test target using doctest, fetched at a pinned release tag with a pinned hash. The tests cover `version()` and that `process` fills the whole buffer with zeros, including for a zero-frame call.
- CMake presets: `dev` and `asan-ubsan`. Warnings are errors for engine code (`-Wall -Wextra -Wpedantic -Werror`).
- The engine must build and pass its tests with both gcc 13 and clang 18.

### 3. `app/`

- An Android app skeleton using the Gradle Kotlin DSL with a single `:app` module.
- One Compose activity that shows the engine version, obtained through one JNI call into a small shared library that links the static engine.
- minSdk 29, targetSdk 36, compileSdk 36 or the newest stable, NDK r30 pinned by its exact version string, `abiFilters` limited to arm64-v8a and x86_64.
- The placeholder application ID and namespace `com.example.padsketch`, clearly marked as a placeholder in a comment, in the README and in the decision log. It must change before any release.
- No Oboe yet. A later contract adds it.

### 4. CI

`.github/workflows/ci.yml` with three jobs:

- `engine`: a gcc and clang matrix that configures, builds and runs the tests with the `dev` preset, plus one run of the `asan-ubsan` preset.
- `app`: sets up a JDK and NDK r30, runs `assembleDebug`, runs the alignment script on the APK and uploads the APK as an artifact.
- `hygiene`: runs the SPDX header check and verifies that `LICENSE` matches the SPDX text byte for byte.

Rules for the workflow: `permissions: contents: read` at the top level, every action pinned to a full commit SHA with the version in a comment, and a Gradle wrapper validation step if a wrapper is committed.

### 5. `scripts/`

- `check-spdx-headers.sh`: fails if any tracked source file (C++, CMake, Kotlin, Gradle Kotlin DSL, shell, YAML) lacks an `SPDX-License-Identifier: GPL-3.0-or-later` line near the top.
- `check-16kb-alignment.sh`: takes an APK, extracts every `.so` and fails unless each PT_LOAD segment is aligned to at least 0x4000.

## Non-goals

- No audio I/O, DSP, sequencer, MIDI, Link or bundle code.
- No UI beyond the version label.
- No release signing, store listing or F-Droid metadata.
- No final product name, logo or application ID.
- No dependency that is not needed by the items above.
- Do not create repositories, push, or open pull requests unless the Remote section below names a remote.

## Constraints

- Every source file starts with an SPDX line in its own comment syntax.
- Versions of the Android Gradle Plugin, Kotlin, the Compose BOM, Gradle, doctest and the exact NDK r30 version string must be current stable releases, verified from official pages on the day of the work and recorded in `THIRD_PARTY.md`. If the exact NDK r30 version string cannot be verified, stop and report it.
- Docs are in plain English with no em dashes. No Ableton marks in names. "Ableton", "Live" and "Move" appear only in factual compatibility statements.
- This workspace cannot reach Maven Central, Google Maven, the Gradle plugin portal, services.gradle.org or dl.google.com. Do not look for other hosts or mirrors. The Gradle and Android parts therefore cannot be built here and are verified by CI on GitHub. GitHub itself is reachable.
- If a Gradle wrapper is committed, generate it with the Gradle that is installed here, record the wrapper JAR's SHA-256 in the hand-back and keep the validation step in CI.
- Commits are small and use Conventional Commits messages.

## Gate

1. Local, with gcc and with clang: `cmake --preset dev`, `cmake --build --preset dev` and `ctest --preset dev` all pass.
2. Local: the `asan-ubsan` preset builds and its tests pass.
3. Local: `scripts/check-spdx-headers.sh` passes, and `scripts/check-16kb-alignment.sh` is exercised against a small synthetic test (one correctly aligned and one misaligned shared object built locally) and gives the right verdict for each.
4. Local: a fresh `git clone` of the branch into a temporary directory reproduces gates 1 to 3.
5. CI, only if the Remote section names a remote: all three jobs are green on the branch.

## Evidence

Attach all of this to the hand-back:

- The branch name and the commit list.
- The exact commands run for gates 1 to 4 with the last lines of their output.
- The `THIRD_PARTY.md` table and the page where each version was verified.
- A list of everything that was not verified locally. The Android build, the alignment check on a real APK and the CI run are expected to be on it.
- If pushed: the CI run URL and the status of each job.
- Any deviation from this contract, with the reason.

## Escalation

Stop and report, without working around the problem, when a step fails twice, when a decision is needed that this contract does not make, or when finishing would need a forbidden dependency or host.

## Remote

No remote exists yet. Work on the local branch `s1-repository-and-ci` in `/home/claude/padsketch`. Do not add a remote, push or open a pull request.

The main session will push the branch to `github.com/arcayne/padsketch` and open a draft pull request once that repository exists, and will send back the CI results if anything fails there. Gate 5 is therefore outside this hand-back. List it as not verified.
