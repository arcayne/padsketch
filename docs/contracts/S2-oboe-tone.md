# Contract S2: Oboe tone

Phase 0, week 1. Risk: high, because it adds the first code on the audio thread and the first native object lifetimes. Implementation: Opus at high effort, following the design in this contract. Review: the main session reads every line, then the owner reads the tone code, the audio callback and the JNI code before merge.

## Context

This is the plan item "W1 Oboe tone": the app opens a low-latency output stream with Google's recipe, plays a tone on tap and shows the stream properties. Its purpose is to prove the audio path end to end (Oboe builds with NDK r30, a stream opens, the engine renders inside the callback) and to collect the first stream properties from a real phone.

Contract S1 is the base. Read `AGENTS.md` first. Its real-time rules, engine boundaries, forbidden dependencies and style rules all apply here.

Decisions that are fixed for this contract:

- Oboe version 1.11.2 exactly. Never 1.11.0, which has a use-after-free in data callbacks. Oboe is licensed Apache-2.0.
- Oboe is built from source and linked statically into `libpadsketch_jni.so`. CMake fetches the release archive with `FetchContent` and a pinned SHA-256, the same way the engine tests fetch doctest. Not the prefab package (a prebuilt binary that needs the shared C++ runtime), not a git submodule and not a vendored copy.
- Archive: `https://github.com/google/oboe/archive/refs/tags/1.11.2.tar.gz`. The main session computed SHA-256 `fcd94c23221770dd720c458c0f49794c4adbb94568ccdf5aaa05a3bcb1e46bf6` on 2026-12-29. Download it yourself and compare. If you get a different value, stop and report.
- Oboe stays out of `engine/`. All Oboe code lives in `app/src/main/cpp/`.
- Threads: the stream is opened, started, stopped and closed on the main thread only. The audio thread only renders. The Oboe error thread only writes atomics.

## Scope

Deliver a branch that contains exactly the following.

### 1. Engine tone, in `engine/`

Add to `padsketch::Engine`:

```cpp
static constexpr double kToneFrequencyHz = 440.0;
static constexpr float kTonePeak = 0.25f;        // about -12 dBFS
static constexpr double kToneRampSeconds = 0.010;

// Wait-free. Safe from any thread, also while process() runs.
void setToneEnabled(bool enabled) noexcept;
[[nodiscard]] bool toneEnabled() const noexcept;
```

Behaviour:

- While the tone is enabled, `process()` renders a sine at `kToneFrequencyHz` with peak `kTonePeak`, identical on both channels.
- Turning the tone on or off ramps the gain linearly over `kToneRampSeconds`, so there is no click. The ramp length in frames is `round(kToneRampSeconds * sampleRate)`, and at least 1. Document the exact per-frame rule in the header.
- The enabled flag is a `std::atomic<bool>`, read once at the start of each `process()` call. Add `static_assert(std::atomic<bool>::is_always_lock_free)`.
- The phase is kept in double precision as cycles in [0, 1) and wraps, so the frequency does not drift.
- When the tone is disabled and the gain has reached zero, the output is exactly `0.0f` and the phase is reset to zero. Enabling the tone during a fade-out ramps back up from the current gain.
- `prepare(sampleRate, maxFrames)` stores both values, computes the phase increment and the ramp step, and resets phase and gain to zero. It does not change the enabled flag. `process()` called before any `prepare()` writes silence.
- The existing `process()` rules stay: `frames` never exceeds `maxFrames`, zero or negative `frames` writes nothing, and nothing in it allocates, locks, logs, throws or does I/O. `std::sin` is allowed.
- Raise the engine version to 0.2.0.

Unit tests with doctest. The existing tests must keep passing. Add tests for:

- Steady state: after the ramp, every sample equals `kTonePeak * sin(2 * pi * kToneFrequencyHz * n / sampleRate)` within 1e-5, and left equals right.
- Peak: the output never exceeds `kTonePeak` by more than 1e-6 and reaches at least 0.249.
- Block independence: with the tone enabled before the first call, rendering the same number of frames in blocks of 1, 7, 64, 480 and `maxFrames` gives bit-identical output.
- No click: across enable, steady state, disable and silence, the largest step between consecutive samples stays below `2 * pi * kToneFrequencyHz / sampleRate * kTonePeak + kTonePeak / rampFrames` plus a small epsilon.
- Fade-out: after the tone is disabled between two calls, the output reaches exact zero within the ramp length and stays there, and the next enable starts again from phase zero.
- Frequency: over exactly one second at 44100, 48000 and 96000 Hz, the count of upward zero crossings is 440 plus or minus 1.
- `prepare()` resets phase and gain and keeps the flag. `process()` before `prepare()` writes silence even with the tone enabled.
- `static_assert` that `setToneEnabled`, `toneEnabled` and `process` are `noexcept`.

### 2. Audio output, in `app/src/main/cpp/`

New files `audio_output.h` and `audio_output.cpp`, in the namespace `padsketch::app`. Follow this design. Do not replace it with another one. If it cannot work, stop and report.

- `EngineDataCallback final : public oboe::AudioStreamDataCallback`. It holds a `std::shared_ptr<padsketch::Engine>`. `onAudioReady` casts `audioData` to `float*`, calls `Engine::process` in chunks of at most `kMaxBlockFrames` (a constant, 1024) until `numFrames` is rendered, and returns `Continue`. It does nothing else: no stream calls, no logging, no locks, no allocation.
- `StreamErrorState`: a struct with `std::atomic<bool> closedByError` and `std::atomic<std::int32_t> lastError`. `ErrorCallback final : public oboe::AudioStreamErrorCallback` holds a `std::shared_ptr<StreamErrorState>`. Its `onErrorAfterClose` stores the error code and sets the flag. It does nothing else, and it never reopens a stream.
- `AudioOutput`: used from the main thread only, and documented as not thread-safe. It owns the `std::shared_ptr<Engine>`, the current `std::shared_ptr<oboe::AudioStream>` and the current `StreamErrorState`.
  - `bool start()`: returns true at once if a stream is already open and has not been closed by an error. Otherwise it drops any old stream, creates a new data callback, a new `StreamErrorState` and a new error callback (a late error from an old stream must never flag the new one), and opens a stream with `Direction::Output`, `PerformanceMode::LowLatency`, `SharingMode::Exclusive`, `AudioFormat::Float` and `ChannelCount::Stereo`. It sets no sample rate, so the device's native rate is used, and it does not call `setFramesPerDataCallback`. Callbacks are passed with the `std::shared_ptr` overloads, because the raw pointer overloads are deprecated in 1.11.2.
  - After a successful open it checks that the stream really has two channels and the float format, and closes it and fails if not. It then calls `setBufferSizeInFrames(2 * getFramesPerBurst())`, calls `engine->prepare(sampleRate, kMaxBlockFrames)`, takes a snapshot of the fixed stream properties, logs them once with `__android_log_print` under the tag `padsketch`, and only then calls `requestStart()`. On any failure it closes the stream, keeps the error text and returns false.
  - `void stop()`: `stop()`, `close()` and `reset()` on the stream, if there is one. It is safe when the stream was already closed by the error path.
  - `bool needsRestart() const`: true when the current stream was closed by an error.
  - `void setToneEnabled(bool)`: forwards to the engine.
  - `std::string describe() const`: plain ASCII, one `key: value` per line. State (running, stopped, failed to open with the reason, or closed after an error with the reason), audio API, sample rate, channel count, format, sharing mode granted, performance mode granted, frames per burst, buffer size in frames, buffer capacity in frames, whether MMAP is used, device id, xrun count or `n/a`, the number of restarts, and the Oboe version text.
- Include only the Oboe headers that are used (`oboe/AudioStream.h`, `oboe/AudioStreamBuilder.h`, `oboe/AudioStreamCallback.h`, `oboe/Definitions.h`, `oboe/OboeExtensions.h`, `oboe/Utilities.h`, `oboe/Version.h`). Do not include the umbrella header `oboe/Oboe.h`. It pulls in `FullDuplexStream.h`, which does not compile on a Linux host, and gate 3 needs the files to pass a host syntax check.
- JNI, in `engine_bridge.cpp`: one process-wide `AudioOutput`, created on first use with `new` and never deleted, so that no destructor runs at process exit while audio is running. Add `startAudio(): Boolean`, `stopAudio()`, `setToneEnabled(enabled: Boolean)`, `audioNeedsRestart(): Boolean` and `streamInfo(): String` next to the existing `engineVersion()`. All of them are called on the main thread only. Say so in `EngineBridge.kt` and in the native file.

### 3. UI, in `app/src/main/kotlin/`

One screen, still one activity, using Compose Foundation only:

- The line `padsketch engine <version>`.
- One large tappable area that toggles the tone. Its text and background colour show whether the tone is on.
- The stream properties text from `streamInfo()` in a monospace font.

Rules:

- `onStart()` calls `startAudio()` and starts a poll every 500 ms with `android.os.Handler` on the main looper. Each poll restarts audio (`stopAudio()` then `startAudio()`) when `audioNeedsRestart()` is true, then refreshes the properties text.
- `onStop()` removes the poll, turns the tone off in the UI state and in the engine, and calls `stopAudio()`. There is no background audio in this contract.
- `onCreate()` sets `FLAG_KEEP_SCREEN_ON` on the window, so that the five-minute test is not cut short by the screen timeout.
- Keep content out of the system bars with `Modifier.safeDrawingPadding()`.
- No coroutines, no new Gradle dependency and no Material components.
- Set `versionCode` 2 and `versionName` "0.2.0".

### 4. Build

- `app/src/main/cpp/CMakeLists.txt`: fetch Oboe with `FetchContent_Declare` (the URL and hash above, `SYSTEM`, `EXCLUDE_FROM_ALL`), add `audio_output.cpp`, and link `oboe` and `log`. Oboe adds `-Werror` to its own debug build, so append `-Wno-error` to the `oboe` target: third-party code is not built with warnings as errors. Build the project's own JNI code with `-Wall -Wextra -Wpedantic -Werror`.
- No prefab, no change of the C++ runtime and no new Gradle plugin.
- Change `.github/workflows/ci.yml` only if the build cannot pass without it, and explain why in the hand-back.

### 5. Docs

- `THIRD_PARTY.md`: a row for Oboe 1.11.2 (Apache-2.0, where it is used, shipped because it is linked statically, verified at the Oboe releases page) and a row for the archive hash.
- `docs/decision-log.md`: a new section for the choices made while implementing S2. It must include how Oboe is consumed and why, the stream settings, the rule that only the main thread manages the stream, the restart by polling, and the tone parameters.
- `README.md`: update the status, say how to try the tone, and mention that CMake's `FETCHCONTENT_SOURCE_DIR_OBOE` points the build at a local Oboe copy for offline builds.
- `docs/device-tests/S2-oboe-tone.md`: the manual test for the owner. Steps: start at low volume, install the debug APK from CI, tap the tone, listen for five minutes, and note any glitch. Include an empty results table with the phone model, Android version, output route, audio API, sample rate, frames per burst, sharing mode, MMAP, xruns at the start and at the end, and glitches heard.
- `docs/contracts/S2-oboe-tone.md`: this contract, unchanged.

## Non-goals

- No instruments, sequencer, MIDI, recording or input stream, Link or bundle code.
- No background audio and no foreground service.
- No latency measurement, tier detection, ADPF, buffer tuning beyond the two-burst rule, device selection or Bluetooth handling.
- No golden-file tests and no RealtimeSanitizer. The plan item "W2 First golden test" adds them.
- No UI beyond the three elements above.
- No change to contract S1 and no restructuring of code that S1 delivered beyond what this scope needs.
- Do not push, fetch, rebase or open a pull request. The Remote section says who does.

## Constraints

- The real-time rules in `AGENTS.md` apply to `Engine::process`, to `EngineDataCallback::onAudioReady` and to everything they call.
- Every new source file starts with the SPDX line. Docs and comments are in plain English with no em dashes. No Ableton marks in names.
- This workspace cannot reach Maven Central, Google Maven, the Gradle plugin portal, services.gradle.org or dl.google.com. Do not look for other hosts or mirrors. There is no Android NDK and no Kotlin compiler here. GitHub is reachable, and so is raw.githubusercontent.com.
- The Kotlin code and the Android build are therefore verified only by CI, after the hand-back. Keep the Kotlin small. Use only long-established APIs, and check each Android, Compose and Kotlin API you use against its source or reference page. List them in the hand-back with the page where each one was checked.
- Read the Oboe 1.11.2 headers from the pinned archive before you write code against them. Do not write Oboe calls from memory.
- Commits are small and use Conventional Commits messages.

## Gate

1. Local, with gcc 13 and with clang 18: `cmake --fresh --preset dev`, `cmake --build --preset dev` and `ctest --preset dev` pass in `engine/`. The `asan-ubsan` preset passes with gcc 13.
2. Local: `scripts/check-spdx-headers.sh` passes.
3. Local: every `.cpp` file in `app/src/main/cpp/` passes a syntax-only compile with clang++-18 and with g++-13, with these commands run from the repository root:

```sh
T=$(mktemp -d)
curl -fsSL -o "$T/oboe.tar.gz" https://github.com/google/oboe/archive/refs/tags/1.11.2.tar.gz
echo "fcd94c23221770dd720c458c0f49794c4adbb94568ccdf5aaa05a3bcb1e46bf6  $T/oboe.tar.gz" | sha256sum -c -
tar -xzf "$T/oboe.tar.gz" -C "$T" oboe-1.11.2/include
mkdir -p "$T/stub/android"
cat > "$T/stub/android/log.h" <<'EOF'
#pragma once
enum { ANDROID_LOG_DEBUG = 3, ANDROID_LOG_INFO = 4, ANDROID_LOG_WARN = 5, ANDROID_LOG_ERROR = 6 };
int __android_log_print(int prio, const char* tag, const char* fmt, ...)
    __attribute__((__format__(printf, 3, 4)));
EOF
JNI=/usr/lib/jvm/java-21-openjdk-amd64/include
for cxx in clang++-18 g++-13; do
  for f in app/src/main/cpp/*.cpp; do
    "$cxx" -std=c++20 -fsyntax-only -Wall -Wextra -Wpedantic -Werror \
      -I engine/include -isystem "$T/oboe-1.11.2/include" \
      -isystem "$JNI" -isystem "$JNI/linux" -isystem "$T/stub" "$f" || exit 1
  done
done
```

   The stub header stays outside the repository.
4. Local: a fresh `git clone` of the branch into a temporary directory reproduces gates 1 to 3.
5. CI, run by the main session after the push: all jobs are green, and the alignment check passes on the APK that now contains Oboe.
6. Device, run by the owner: on one phone the tone plays for five minutes with no audible glitch, following `docs/device-tests/S2-oboe-tone.md`.

Gates 5 and 6 are outside the hand-back. List them as not verified.

## Evidence

Attach all of this to the hand-back:

- The branch name and the commit list.
- The exact commands run for gates 1 to 4 with the last lines of their output.
- The SHA-256 you computed for the Oboe archive.
- The new rows in `THIRD_PARTY.md`.
- The list of Android, Compose and Kotlin APIs used, each with the page where it was checked.
- A list of everything that was not verified locally. The Android build, the Oboe build with NDK r30, the behaviour on a device and the CI run are expected to be on it.
- Any deviation from this contract, with the reason.

## Escalation

Stop and report, without working around the problem, when a step fails twice, when a decision is needed that this contract does not make, when the design in section 2 cannot work, or when finishing would need a forbidden dependency or host.

## Remote

`origin` is `github.com/arcayne/padsketch`. Pull request 1 (contract S1) is open there and not merged yet.

Work on the local branch `s2-oboe-tone` in `/home/claude/padsketch`. It starts from the S1 branch `s1-repository-and-ci` at commit `0983b91`. Do not push, fetch, rebase or open a pull request, and do not change any other branch.

The main session will put the branch on top of `main` once pull request 1 is merged, push it, open a draft pull request and send back the CI results if anything fails there.

## Amendment 1, from the review on 2026-12-29

The review of the first hand-back found gaps in this contract. The rules below replace the earlier text where they differ. Everything else stands.

1. `Engine::prepare()` with a sample rate that is not a positive, finite number leaves the engine unprepared, so `process()` writes silence until a valid `prepare()`. Add a test for zero, a negative value, NaN and infinity.
2. A failed `setBufferSizeInFrames` is not fatal. `start()` logs one warning, keeps the stream and reports the buffer size that the stream itself returns.
3. The poll calls `startAudio()` on every tick and no longer checks `audioNeedsRestart()` first. `AudioOutput::start()` already does nothing while a healthy stream is open, replaces a stream that an error closed, and tries again after a failed start. This adds the retry that was missing, and it recovers within one tick when another activity instance has stopped the stream. Remove `audioNeedsRestart()` from the JNI bridge and from `EngineBridge.kt`, because nothing calls it any more. `AudioOutput::needsRestart()` stays.
4. `docs/device-tests/S2-oboe-tone.md` says that a click when leaving the app while the tone plays is a known limit of this version and does not count as a glitch. The stream closes before the fade-out has finished.

Update the rows in `docs/decision-log.md` that these rules change, and add rows for rules 1 and 3.
