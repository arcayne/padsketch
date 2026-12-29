# Contract S4: Voices and event queue

Phase 0, week 2. Risk: high, because it adds a lock-free queue, voices and new code in `Engine::process`, which runs on the audio thread. Implementation: Opus at high effort, as a separate thread. Review: the main session reads every line, reruns the gates from a fresh clone and checks the new golden file against a model of its own. The owner reads the queue, the voices and the changes to `process` before the merge, and approves the merge.

## Context

The plan item is "W2 Pads and voices": a 16-pad Compose grid, one non-blocking native call, a lock-free queue and sample playback from a fixed voice pool. Its gate is that fast two-hand rolls play with no dropped or stuck notes.

That item is split into two contracts, so that each pull request stays small enough to read line by line:

- **S4, this contract.** The engine side: the queue, the test kit, the voices and the counters, with a second golden pattern. Everything in it is checked on a desktop and in CI. Nothing changes in `app/`.
- **S5, the next contract.** The app side: the pad grid, the native call, the counters on the screen and the device test with two-hand rolls.

Decisions that are already fixed and must not be reopened here:

- **No sample files yet.** The 16 pad sounds are a built-in test kit, computed in `Engine::prepare` at the sample rate of the stream. So there is no file format, no decoder, no resampler and no new dependency. Real samples arrive with the sound packs in a later contract.
- **One-shot notes.** A pad event starts a note that plays to the end of its sample. There is no note-off.
- **Events apply at the start of the next block.** Events at sample offsets inside a block arrive with the sequencer.
- **One producer at a time.** The queue has one producer and one consumer. Only one thread at a time may call `triggerPad`, and never while `prepare` runs. In the app both calls come from the main thread.
- **The engine sums in double and converts to float once per frame.** A compiler that fuses a multiply and an add then changes the result by one float step at most, and only in rare frames. Gate 8 watches that.
- **The tone stays as it is.** The tone path, its tests and `host/golden/tone-pattern.wav` do not change.

## Scope

Deliver a branch that contains exactly the following.

### 1. The queue, in `engine/include/padsketch/spsc_queue.h`

A header-only class template `SpscQueue<T, Capacity>` for one producer thread and one consumer thread.

- `Capacity` is a power of two and `T` is trivially copyable. Both are checked with `static_assert`. The slots are a `std::array<T, Capacity>` inside the object, so the queue never allocates.
- Two `std::atomic<std::size_t>` counters, `head_` and `tail_`, count the pops and the pushes. They only grow, and a slot index is the counter masked with `Capacity - 1`. All `Capacity` slots are usable. A `static_assert` checks that the atomic type is always lock-free.
- `bool push(const T& value) noexcept`, producer only: load `tail_` relaxed and `head_` with acquire. If `tail - head == Capacity`, return false. Otherwise write the slot, store `tail + 1` to `tail_` with release and return true.
- `bool pop(T& value) noexcept`, consumer only: load `head_` relaxed and `tail_` with acquire. If they are equal, return false. Otherwise read the slot, store `head + 1` to `head_` with release and return true.
- No other member functions, no padding against false sharing and no `std::hardware_destructive_interference_size`.
- A comment at the top states the thread rules and why each memory order is enough.

### 2. The test kit, in `engine/include/padsketch/test_kit.h` and `engine/src/test_kit.cpp`

One function returns the sample of one pad as mono floats. It allocates, so it is never called on the audio thread.

With `rate` as the sample rate, for pad `p` from 0 to 15:

- Semitone offsets: `0, 3, 5, 7, 10, 12, 15, 17, 19, 22, 24, 27, 29, 31, 34, 36`. The frequency is `f = 220 * 2^(offset[p] / 12)` Hz.
- Length: `L = max(2, round(0.25 * rate))` frames. Tail: `F = min(L - 1, max(1, round(0.005 * rate)))` frames.
- For `n` from 0 to `L - 1`, with `t = n / rate`:
  `x[n] = kPadPeak * exp(-t / 0.05) * sin(2 * pi * f * t) * w[n]`, where `w[n] = min(1, (L - 1 - n) / F)`.
- `kPadPeak` is 0.25. Each value is computed in double from `n`, with no running phase, and then converted to float.

So every sample starts at zero and its last frame is zero. The three time constants and the peak are named constants.

### 3. The engine API, in `engine/include/padsketch/engine.h`

Constants: `kPadCount = 16`, `kVoiceCount = 32`, `kEventQueueCapacity = 256`, `kStealFadeSeconds = 0.002`.

- `bool triggerPad(int pad, float velocity) noexcept`. Wait-free, and it makes no system call. Only one thread at a time may call it, and never while `prepare` runs. If `pad` is outside 0 to 15 or `velocity` is not finite, it returns false and counts nothing. Otherwise it clamps the velocity to the range 0 to 1 and pushes one event. It returns true if the event was queued and false if the queue was full.
- `Stats stats() const noexcept`. Safe from any thread. It returns a copy of these counters, read one by one:
  - `eventsQueued`: accepted calls of `triggerPad`.
  - `eventsDropped`: calls refused because the queue was full.
  - `notesStarted`: notes that began to sound.
  - `voicesStolen`: voices taken from a sounding note.
  - `notesDropped`: notes lost because no voice could be taken.
  - `activeVoices`: voices that were not free at the end of the last `process` call.
- Each counter is an atomic of 32 bits that is always lock-free. The first two are written only by the thread that calls `triggerPad`, the others only by the audio thread, with relaxed stores. The audio thread may keep plain copies and publish them once per `process` call. The counters run from construction and wrap around. The one exception is that `prepare` sets `activeVoices` to zero, which is safe because `process` is not running then.
- When the queue is empty and no voice is stealing, `eventsQueued` equals `notesStarted` plus `notesDropped`, as long as no `prepare` call has discarded an event or a pending note.
- `prepare` now also builds the test kit for the new sample rate, frees all voices and empties the queue. Emptying is safe because neither `process` nor `triggerPad` runs during `prepare`. Events and pending notes that it discards are not counted. With an invalid sample rate the kit is empty and the engine stays unprepared, as before.
- The comments in the header state all of this, in the style of the existing ones.

### 4. Voices, in `engine/src/engine.cpp`

A fixed array of `kVoiceCount` voices inside the engine. A voice is free, playing or stealing.

At the start of each `process` call, after the existing checks for `frames <= 0` and for an unprepared engine, the engine pops events until the queue is empty or `kEventQueueCapacity` events are popped. For each event, in order:

1. If a voice is free, the free voice with the lowest index starts the note: position 0, gain equal to the velocity.
2. Otherwise, if a voice is playing, the playing voice whose note started first becomes stealing. It keeps the new note as its pending note, and `voicesStolen` goes up.
3. Otherwise every voice is stealing. The note is lost and `notesDropped` goes up.

Every note that starts gets the next start number, and `notesStarted` goes up. That holds for a pending note too, at the moment it starts.

Then, for each frame:

1. The tone is computed exactly as today, but kept as a double.
2. Each voice, in index order, adds to that value:
   - Playing: `gain * x[position]`. The position goes up by one. At `L` the voice is free.
   - Stealing: the fade counter, which started at `stealFadeFrames = max(1, round(kStealFadeSeconds * rate))`, goes down by one first. The voice adds `gain * (fadeCounter / stealFadeFrames) * x[position]`, and the position goes up by one. If the counter is now zero or the position is `L`, the pending note starts in this voice, and its first frame sounds in the next frame.
3. The sum is clamped to the range -1 to 1, converted to float and written to both channels.

So a steal delays the new note by at most `stealFadeFrames` frames, and the last frame of a fade is exactly zero. While the engine is unprepared, `process` writes silence and leaves the queue alone.

Everything on this path follows the real-time rules in `AGENTS.md`. The loop over events and the loops over voices are bounded by the constants.

### 5. Engine version and build

- The engine version becomes 0.3.0.
- A new preset `tsan` in `engine/CMakePresets.json` builds and runs the engine tests with ThreadSanitizer. A report must make the test fail. Read <https://clang.llvm.org/docs/ThreadSanitizer.html> before you write it. Do not write flags or options from memory.

### 6. Engine tests, in `engine/tests/`

With doctest, in new files next to `engine_test.cpp`. They cover at least:

- **Queue.** An empty queue pops nothing. Values come out in the order they went in. Exactly `Capacity` pushes fit, and the next one fails. The queue still works after the counters have passed `Capacity` many times.
- **Queue, two threads.** One thread pushes the numbers 0 to 199999 and retries while the queue is full. A second thread pops until it has them all, and checks that they arrive in order with none missing.
- **Test kit.** The length at 48000 Hz and at 44100 Hz. The first and the last frame are exactly zero. No value exceeds `kPadPeak`. Chosen frames match the formula within 1.0e-6. Two pads differ.
- **Notes.** A note sounds from the first frame of the next `process` call and equals `velocity * x`, on both channels. Two pads add up. The same pad twice adds up. After `L` frames the output is exactly zero and `activeVoices` is zero. The block size does not change the output when the events arrive at the same frames.
- **Arguments.** A pad of -1 or 16 and a velocity of NaN or infinity are refused and counted nowhere. Velocities of -1 and 2 play as 0 and 1.
- **Pool.** With 32 notes sounding, the next note steals the note that started first, the stolen note fades to exactly zero within `stealFadeFrames`, and the new note starts right after. With 32 notes sounding, 40 more in one block give 32 steals and 8 dropped notes.
- **Queue full.** The 257th event before a `process` call is refused, `triggerPad` returns false and `eventsDropped` is 1.
- **Counters.** In the runs above without a `prepare` call in the middle, once the queue is empty and no voice is stealing, `eventsQueued` equals `notesStarted` plus `notesDropped`.
- **Clamp.** Eight notes of pad 0 at velocity 1 in one block never leave the range -1 to 1, and reach 1.
- **Prepare.** It cuts sounding notes, discards queued events, keeps the counters apart from `activeVoices`, and rebuilds the kit for a new sample rate.
- **Engine, two threads.** The test calls `prepare` before it starts the threads. One thread then calls `triggerPad` 20000 times and retries while the queue is full. A second thread calls `process` until all events are consumed and all voices are free. At the end `eventsQueued` is 20000 and equals `notesStarted` plus `notesDropped`.

All existing tone tests stay and pass unchanged.

### 7. The host, in `host/`

- A second pattern, `renderPadPattern()`: 48000 Hz, stereo, blocks of 192 frames, 110 blocks, so 21120 frames. `Engine::prepare(48000.0, 192)` once. Between blocks, as the app's main thread would:

  | Before block | Action |
  | --- | --- |
  | 0 | Pad 0 at velocity 1.0 |
  | 4 | Pad 5 at 0.5 |
  | 6 | Pad 0 at 0.75 |
  | 10 | Pads 0, 4, 8 and 12 at 0.5 |
  | 20 | Tone on |
  | 22 | Pad 9 at 1.0 |
  | 26 | Tone off |
  | 30 | Pads 0 to 15 in order at 0.1 |
  | 31 | Pads 0 to 15 in order at 0.1 |
  | 32 | Pads 0 to 15 in order at 0.1 |
  | 40 | Pads 0 to 15 in order at 0.05, three times over |

  At the end the counters are: 104 events queued, 0 events dropped, 88 notes started, 56 voices stolen, 16 notes dropped and 0 active voices. All frames from frame 19775 on are exactly zero, and no sample reaches the clamp.
- The call to `triggerPad` goes through a wrapper of its own that carries `PADSKETCH_NONBLOCKING`, like the wrapper around `process`. RealtimeSanitizer then watches the producer side too.
- The commands take the pattern as their first argument: `padsketch_host render <tone|pads> <out.wav>` and `padsketch_host check <tone|pads> <golden.wav>`. The line that `check` prints starts with the pattern name. The exit codes stay as they are, and an unknown pattern is a usage error.
- `host/golden/pad-pattern.wav`, generated once with the `dev` build on the local machine, about 169 KB. `host/golden/README.md` gets the same facts for it as for the first file.
- ctest runs the golden check for both patterns, in every preset.
- Host tests: the pad pattern has 21120 frames, equal channels, the counters above, exact silence from frame 19775 on and no sample at 1 or above. The pad pattern scaled by 1.001 does not match its golden file.

### 8. CI

- One new entry in the engine job: preset `tsan` with `clang++-22` on `ubuntu-26.04`. It installs `libclang-rt-22-dev` with `apt-get` first, exactly as the `rtsan` entry of the host job does. That runner, compiler and package are the ones that run 52532593985 showed to work, and the file list of the package at packages.ubuntu.com, read on 2026-12-29, holds the ThreadSanitizer runtime for x86_64. The engine job gets a runner key in its matrix for this, as the host job has, and its three existing entries stay on `ubuntu-24.04`.
- Nothing else changes. The host job already runs every ctest test, so its four entries pick up the second golden check.

### 9. Docs

- `README.md` and `AGENTS.md`: the `tsan` commands for the engine, the new form of the host commands, and a line in the definition of done that the `tsan` tests pass.
- `docs/decision-log.md`: rows for the fixed decisions above and for every choice you make where this contract leaves one open.
- `THIRD_PARTY.md`: the row for Clang 22 names the `tsan` entry of the engine job as well. No new row is expected. Say so in the hand-back.

## Non-goals

- No change under `app/`. The app keeps its version and its screen. It links the new engine and must still build.
- No change to the tone path, the tone tests or `host/golden/tone-pattern.wav`.
- No note-off, no choke groups, no per-pad volume, no pan and no pitch.
- No sample files, no decoder, no resampler and no pack format.
- No events at sample offsets inside a block, and no transport.
- No limiter. The clamp is the only protection against overload.
- No `[[clang::nonblocking]]` on `Engine::process` or `Engine::triggerPad` themselves, and no RealtimeSanitizer run of the engine tests.
- No new dependency.

## Known limits

- ThreadSanitizer finds data races that happen in a run. It does not prove that the memory orders of the queue are right, least of all on x86_64, where a weaker order often behaves like a stronger one. The owner's read at gate 10 is the check on them.
- This contract changes code that the app runs in its audio callback, and no phone runs it before S5. The app does not call `triggerPad` yet, so on a phone only the tone path, the clamp and the longer `prepare` are in use.
- `prepare` computes 16 samples of a quarter of a second each, on the thread that opens the stream. The time this takes on a phone is measured in S5.
- A steal delays the new note by up to 2 ms. With 32 voices and samples of a quarter of a second, playing by hand does not reach a steal.

## Constraints

- Every new source file starts with the SPDX line. Docs and comments are in plain English with no em dashes. No Ableton marks in names.
- The local machine is a Mac with Apple clang 21 and with CMake 3.31.5 and Ninja from the Android SDK. It has no gcc 13 and no clang 18, and Apple clang rejects `-fsanitize=realtime`. Apple clang does support ThreadSanitizer, so the `tsan` preset is verified locally. Its CI entry with Clang 22 on Linux is verified only after the hand-back.
- The app builds with JDK 21 from Android Studio and with the Android SDK that is already installed. Do not install software.
- Do not regenerate `host/golden/tone-pattern.wav`. If its check fails, the tone path changed, and that is a defect.
- Commits are small and use Conventional Commits messages.

## Gate

1. Local, in `engine/`: `cmake --fresh --preset X`, `cmake --build --preset X` and `ctest --preset X` pass for `dev`, `asan-ubsan` and `tsan`, with no warning.
2. Local, in `host/`: the same three commands pass for `dev` and `asan-ubsan`. Both golden checks print a match. `git diff` against the commit that added this contract shows no change to `host/golden/tone-pattern.wav`.
3. Local: `./gradlew :app:assembleDebug` passes and `scripts/check-16kb-alignment.sh` passes on the APK. `git diff --stat` against the commit that added this contract shows no change under `app/`, `scripts/` or `docs/contracts/`.
4. Local: `scripts/check-spdx-headers.sh` passes.
5. Local, with nothing committed and everything reverted afterwards:
   - With the decay constant of the test kit changed from 0.05 to 0.0501, `check pads` exits with 1 and `check tone` exits with 0.
   - With `kVoiceCount` changed from 32 to 31, `check pads` exits with 1.
   - With both reverted, both checks exit with 0.
6. Local: a fresh `git clone` of the branch into a temporary directory reproduces gates 1 to 4.
7. CI, run by the main session after the push: all jobs are green, the old ones and the new `tsan` entry. The log of the `tsan` entry shows that the two-thread tests ran. The log of the `rtsan` entry shows both golden checks and the planted violation.
8. The main session records the largest difference that each host entry printed for each pattern. If any is above 1.0e-7, it stops and decides with the owner whether the tolerance still fits.
9. The main session renders the pad pattern with a model of its own, written from this contract, and compares it with the golden file.
10. The owner reads `spsc_queue.h`, the voice code and the changes to `process`, with a walkthrough from the main session.

Gates 7 to 10 are outside the hand-back. List them as not verified. If a CI entry fails, the main session sends the log back, and that counts as a failed attempt.

## Evidence

Attach all of this to the hand-back:

- The branch name and the commit list.
- The exact commands run for gates 1 to 6 with the last lines of their output, including the lines that `padsketch_host check` prints.
- The size and the SHA-256 of both golden files, and the new text of `host/golden/README.md`.
- The counters at the end of the pad pattern.
- The lines of the ThreadSanitizer documentation that the preset relies on.
- The new rows in `docs/decision-log.md`.
- A list of every function that can run on the audio thread after this change, and for each one a sentence on why it does not allocate, lock, wait or call the system.
- A list of everything that was not verified locally. The builds with gcc 13 and clang 18, the `rtsan` preset, the `tsan` entry on Linux and the CI run are expected to be on it.
- Any deviation from this contract, with the reason.

## Escalation

Stop and report, without working around the problem, when a step fails twice, when a decision is needed that this contract does not make, when the counters of the pad pattern differ from the ones above, when the tone golden check fails, when ThreadSanitizer reports a race that you cannot explain, or when finishing would need a new dependency.

## Remote

`origin` is `github.com/arcayne/padsketch`. Pull requests 1 to 3 are merged.

Work on the local branch `s4-voices-and-event-queue`, on top of the commit that adds this contract. Do not push, fetch, rebase or open a pull request, do not change any other branch, and do not change this contract.

The main session pushes the branch, opens a draft pull request and sends back the CI results if anything fails there. It does both only when the owner says so.
