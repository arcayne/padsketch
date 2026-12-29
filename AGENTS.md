# Rules for coding agents

These rules apply to every change in this repository.

## Contract workflow

- Work from one contract in `docs/contracts/`. The contract is the only source of scope.
- One contract per pull request. Keep the diff small and leave out anything the contract does
  not ask for.
- Do not edit a contract while implementing it. If it is wrong or incomplete, stop and report.
- When the contract leaves a choice open, take the simpler option and record it in
  `docs/decision-log.md`.
- Attach the evidence the contract asks for: the commands you ran, the end of their output, and
  a list of what you did not verify.
- Use small commits with Conventional Commits messages.

## Real-time rules

Code that runs on the audio thread, which includes `Engine::process` and everything it calls,
must not:

- allocate or free memory
- take locks or wait on anything
- do file, network or other I/O
- call into JNI
- log
- throw exceptions

Allocate in `Engine::prepare`, which never runs on the audio thread.

## Engine boundaries

- `engine/` contains no Android code and no JNI. JNI code lives in `app/src/main/cpp/`.
- The app uses the engine through `add_subdirectory`. Never copy engine files into `app/`.
- Third-party code in `engine/` must have a permissive licence: MIT, BSD, Apache-2.0, MPL-2.0,
  zlib or ISC. Third-party GPL code is not allowed there.

## Forbidden dependencies

- Google Play Services
- Firebase
- Crashlytics
- Play Core
- any other proprietary library

Every new dependency needs a contract that asks for it and a row in `THIRD_PARTY.md`.

## Build and test commands

Engine, from `engine/`:

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev

cmake --preset asan-ubsan
cmake --build --preset asan-ubsan
ctest --preset asan-ubsan

cmake --preset tsan
cmake --build --preset tsan
ctest --preset tsan
```

Run the `dev` commands with gcc 13 and with clang 18. Choose the compiler when configuring:

```sh
CXX=g++-13 cmake --fresh --preset dev
CXX=clang++-18 cmake --fresh --preset dev
```

Host, from `host/`:

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev

cmake --preset asan-ubsan
cmake --build --preset asan-ubsan
ctest --preset asan-ubsan
```

The host tests include the golden check of both patterns. To run one check alone, after the `dev`
build:

```sh
./build/dev/padsketch_host check tone golden/tone-pattern.wav
./build/dev/padsketch_host check pads golden/pad-pattern.wav
```

Never regenerate a golden file to make a test pass. The preset `rtsan` needs clang 20 or later
with its runtime library, and it runs in CI.

App, from the repository root:

```sh
./gradlew :app:testDebugUnitTest
./gradlew :app:assembleDebug
scripts/check-16kb-alignment.sh app/build/outputs/apk/debug/app-debug.apk
```

Hygiene, from the repository root:

```sh
scripts/check-spdx-headers.sh
```

## Style

- Every source file starts with `SPDX-License-Identifier: GPL-3.0-or-later` in its own comment
  syntax. In shell scripts the line comes right after the shebang.
- Write docs, comments and commit messages in plain English with no em dashes.
- Do not use Ableton marks in names. "Ableton", "Live" and "Move" appear only in factual
  statements about compatibility.

## Definition of done

- Everything in the contract's scope is delivered, and nothing else.
- The engine builds without warnings and its tests pass with gcc 13 and clang 18.
- The host builds without warnings and its tests pass.
- The `asan-ubsan` tests pass.
- The `tsan` tests of the engine pass.
- The unit tests of the app pass.
- New behaviour has tests.
- `scripts/check-spdx-headers.sh` passes.
- The app builds and its APK passes the alignment check. If you cannot build it locally, say so
  and rely on CI.
- All CI jobs are green.
- `THIRD_PARTY.md` and `docs/decision-log.md` are up to date.
- The evidence is attached to the pull request.
