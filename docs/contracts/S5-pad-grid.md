# Contract S5: Pad grid

Phase 0, week 2. Risk: high, because it adds a function to the JNI bridge and the first caller of `Engine::triggerPad`. The Compose code is low risk. Implementation: Opus at high effort, as a separate thread. Review: the main session reads every line and reruns the gates from a fresh clone. The owner reads the JNI function, the changes to `AudioOutput` and the pointer handler before the merge, runs the device test with the main session, and approves the merge.

## Context

The plan item is "W2 Pads and voices": a 16-pad Compose grid, one non-blocking native call, a lock-free queue and sample playback from a fixed voice pool. Its gate is that fast two-hand rolls play with no dropped or stuck notes, and its evidence is a screen recording with audio.

Contract S4 delivered the engine side: the queue, the test kit, the voices and the counters. This contract is the app side. It changes nothing under `engine/` or `host/`.

The spec has four touch rules for pads:

1. A pad sends its note from pointer-down through a non-blocking native call. It never waits for a frame.
2. One pointer handler covers the whole pad grid, with unbuffered dispatch requested.
3. Pad visuals update in the draw phase only.
4. Velocity comes from where the finger lands on the pad. A fixed-velocity option stays available.

Facts that the main session checked in the Android documentation and source on 2026-12-29. Read the pages again before you write the code, and do not write API names or behaviour from memory:

- `@FastNative` and `@CriticalNative` are public API from API level 34 only. The JNI tips page says they are likely to work on Android 8 to 13, without a compatibility test behind them. <https://developer.android.com/training/articles/perf-jni>, <https://developer.android.com/reference/dalvik/annotation/optimization/CriticalNative>
- The functions of `AwaitPointerEventScope` resume synchronously. So a handler in `awaitPointerEventScope` runs on the main thread while the view dispatches the touch event, with no wait for a frame. <https://developer.android.com/reference/kotlin/androidx/compose/ui/input/pointer/AwaitPointerEventScope>
- Android batches move events to the frame. The `MotionEvent` reference describes batching for move events only, and `InputConsumer.cpp` on the main branch of the Android source starts a batch only for move and hover-move events. So down and up events are delivered when they arrive. This is read from the current source and was not checked for each API level from 29 to 36. <https://developer.android.com/reference/android/view/MotionEvent>, <https://android.googlesource.com/platform/frameworks/native/+/refs/heads/main/libs/input/InputConsumer.cpp>
- A state that is read only inside a draw modifier re-runs only the draw phase. <https://developer.android.com/develop/ui/compose/phases>
- The Compose BOM 2026.12.00, which the app already uses, maps to Compose UI 1.13.1. The pointer input APIs named here are stable in it.

Decisions that are already fixed and must not be reopened here:

- **A plain JNI call.** `triggerPad` is a normal `external fun` with no annotation, because the minimum SDK is 29 and the annotations are public only from API level 34. The native function makes no `JNIEnv` call, uses no Java object, takes no lock, allocates nothing and does not log. A plain call still changes the thread state on the way in and out, and its return can wait if the runtime is suspending threads. That is a known limit, and the device test records the delay.
- **Main thread only.** `triggerPad` is called on the main thread, like every other function of the bridge. `prepare` also runs there, so the rule of S4 holds: one producer at a time, and never while `prepare` runs.
- **No unbuffered dispatch yet.** This contract acts on down events only, and those are not batched. Asking for unbuffered dispatch would only add move events on the main thread during a roll. The request comes back with the first feature that reads moves, such as slides. This departs from touch rule 2 and is recorded in the decision log. The device test counts the delay of every down event, and the section "Device test" says which result reopens this decision.
- **No pad plays while no stream is healthy.** `AudioOutput` refuses a pad when no stream is open or the stream has reported an error. Otherwise the event would wait in the queue and be discarded by the next `prepare`.
- **Velocity from the vertical position.** The top edge of a pad plays at 1.0 and the bottom edge at 0.25. The fixed mode plays every note at 1.0. The app starts in the position mode.
- **Every point of the grid belongs to a pad.** The gaps between pads are only drawn.
- **A note fires on the down event only.** A finger that slides to another pad plays nothing.
- **The activity may still be relaunched.** A rotation or another configuration change stops the audio, as today. The device test locks the rotation.

## Scope

Deliver a branch that contains exactly the following.

### 1. The native call, in `app/src/main/cpp/`

- `bool AudioOutput::triggerPad(int pad, float velocity)`. Main thread only. If no stream is open or `needsRestart()` is true, it returns false and does not call the engine. Otherwise it returns `engine_->triggerPad(pad, velocity)`. It does not log, allocate or call the stream.
- `Java_com_example_padsketch_EngineBridge_triggerPad(JNIEnv*, jobject, jint, jfloat)` in `engine_bridge.cpp` returns the result as a `jboolean`. It uses neither the environment nor the object.
- `AudioOutput::start()` measures the time of `engine_->prepare(...)` with `std::chrono::steady_clock` and keeps it in microseconds.
- `AudioOutput::describe()` prints its lines in this order: `state`, `xruns` (if a stream is open), `restarts`, then `events queued`, `events dropped`, `notes started`, `voices stolen`, `notes dropped` and `active voices` from `Engine::stats()`, then `prepare us`, then the stream properties as today, then `oboe`. The text stays plain ASCII.

### 2. The bridge, in `EngineBridge.kt`

`external fun triggerPad(pad: Int, velocity: Float): Boolean`, with a comment that states what it returns and that it is for the main thread only.

### 3. The pad logic, in a new Kotlin file without Compose or Android types

Pure functions, so that plain unit tests cover them. For a grid of width `W` and height `H` in pixels and a point `(x, y)` relative to its top left corner:

- `column = clamp(floor(4 * x / W), 0, 3)` and `rowFromTop = clamp(floor(4 * y / H), 0, 3)`.
- `pad = (3 - rowFromTop) * 4 + column`. So pad 0 is at the bottom left, the pads run left to right, and pad 15 is at the top right.
- Position mode: with `f = clamp(4 * y / H - rowFromTop, 0, 1)`, the velocity is `top - (top - floor) * f`, where `top` is 1.0 and `floor` is 0.25. Fixed mode: the velocity is 1.0.
- If `W` or `H` is not positive, there is no pad and nothing is sent.
- A small tracker for the lit pads. It remembers on which pad each pointer went down. For a list of the pointers that are still pressed it returns a mask of 16 bits, with a bit set for each pad that has at least one such pointer. A pointer that is no longer in the list is forgotten. It handles at least 16 pointers at once and allocates nothing per event.

The four numbers above are named constants: 4 pads per side, the top velocity, the floor velocity and the fixed velocity.

### 4. The grid, in a new Kotlin file

One composable draws the 16 pads and handles all their touches.

- One `pointerInput` modifier on the grid, with one loop in `awaitPointerEventScope`. There is no handler per pad.
- For each change in an event that has just gone down, in the order of the list, the handler works out the pad and the velocity, calls `EngineBridge.triggerPad` at once, inside the handler, and consumes the change. It does not launch a coroutine, post to a handler or wait for a state.
- After each event it updates the lit mask from the pointers that are still pressed. The mask must also clear when the system cancels the touches. Say in the hand-back how the code learns of a cancel.
- The mask is one Compose state that is read only inside a draw modifier. One draw modifier draws all 16 pads: a lit pad in one colour and an unlit pad in another, with a visible gap between pads.
- The handler keeps plain counts that are not Compose state: the down events it handled, the calls that returned false, the delay of the last down event, the largest delay so far, and how many delays fell into each of four ranges: under 4 ms, 4 to 7 ms, 8 to 15 ms, and 16 ms or more. The delay is `SystemClock.uptimeMillis()` right before the call, minus the time of the change. Confirm in the documentation that the time of the change is on the same clock. If it is not, stop and report.
- The composable counts its own compositions in a plain field.
- The handler allocates nothing per event beyond what Compose itself does.

### 5. The screen, in `MainActivity.kt`

From top to bottom, in portrait:

- The line `padsketch engine <version>`, as today.
- One row with the tone button and the velocity button, each about 48 dp high. The tone button works as today. The velocity button switches between "Velocity: position" and "Velocity: fixed".
- The pad grid: a square, centred, as large as fits while the text below keeps at least a third of the height.
- The info text, scrollable as today. The 500 ms poll builds it. It starts with these lines, followed by the text of `streamInfo()`:
  - `pad touches`: down events handled
  - `pad refused`: calls of `triggerPad` that returned false
  - `touch delay ms`: the last and the largest, as `last 3, max 7`
  - `touch delays`: the four counts, as `under 4: 120, 4 to 7: 30, 8 to 15: 2, 16 up: 0`
  - `grid compositions`

The grid must not recompose when a pad is touched or when the poll updates the text. The app keeps using Compose Foundation only, with no Material library.

### 6. App version

`versionCode` 3 and `versionName` "0.3.0".

### 7. Unit tests

- A new test dependency: JUnit 4, as `testImplementation("junit:junit:<version>")` with the latest 4.13 release. Check the version and the licence at <https://central.sonatype.com/artifact/junit/junit> before you add it. The expected licence is EPL-1.0. It is used by the tests only and is not part of the APK. If the licence differs, stop and report.
- Tests in `app/src/test/kotlin/`, run with `./gradlew :app:testDebugUnitTest`. They cover at least:
  - The centre of each of the 16 cells gives the pads 0 to 15 in the order above.
  - The four corners and points on the outer edges, including `x == W` and `y == H`, give valid pads.
  - A point just left and just right of a cell border gives the two neighbouring pads.
  - The velocity is 1.0 at the top edge of a cell and 0.625 in its middle, in every row. It falls towards 0.25 just above the bottom edge of a cell, and it is exactly 0.25 at `y == H`. It never leaves the range 0.25 to 1.0. The fixed mode always gives 1.0.
  - A grid with no width or no height gives no pad.
  - The tracker: one pointer lights one pad, two pointers on one pad keep it lit until both are gone, a pointer that slides keeps its first pad, an empty list clears the mask, and a pointer id that is used again after it left lights its new pad.
- No Robolectric, no instrumented tests and no other test library.

### 8. CI

The `app` job runs `./gradlew :app:testDebugUnitTest` before it builds the APK. Nothing else changes.

### 9. Docs

- `docs/device-tests/S5-pad-grid.md`, with the steps and the pass rule of the section "Device test" below and two empty result tables.
- `docs/device-tests/S2-oboe-tone.md`: step 1 no longer names a fixed engine version, and step 3 says "the tone button". Its results stay as they are.
- `README.md` and `AGENTS.md`: the unit test command, and a line in the definition of done that the app's unit tests pass.
- `THIRD_PARTY.md`: a row for JUnit 4, and a row for each library that it brings in. Hamcrest is expected. List them with `./gradlew :app:dependencies --configuration debugUnitTestRuntimeClasspath` and check each licence at its source.
- `docs/decision-log.md`: rows for the fixed decisions above and for every choice you make where this contract leaves one open.

## Device test

The owner runs it with the main session, on a debug build. The doc you write holds these steps.

Before the start: turn off auto-rotate and lay the phone flat on a table. Turn on Do Not Disturb. Turn off multi-finger system gestures, if the phone has any, for example a three-finger screenshot. Use the speaker or wired headphones, and do not change the route during the test.

1. Open padsketch. The first line reads `padsketch engine` and the engine version of the build, which is 0.3.0 for this contract. The info text says `state: running`. Note the stream properties and `prepare us`.
2. Tap each pad once, from the bottom left to the top right, row by row. There are 16 sounds and the pitch rises. Each pad lights while a finger is on it.
3. In the position mode, tap one pad near its top edge and near its bottom edge. The top is louder. Switch to the fixed mode and tap the same two places. They are equally loud. Stay in the fixed mode.
4. Put four fingers on four pads at the same moment. Four sounds start together.
5. Wait one second in silence. Take reading A: all lines of the info text down to `prepare us`, with the text scrolled to its top. A reading is a screenshot, taken by the owner or by the main session over adb.
6. Play two-hand rolls as fast as you can for 20 seconds on two pads, then for 20 seconds on two other pads. Then tap with all ten fingers on many pads for 10 seconds. Listen: every hit sounds, and nothing keeps sounding after you stop.
7. Wait one second in silence. Take reading B.
8. Start the system screen recorder with device audio. Note whether `restarts` or the stream properties changed. Play rolls for 10 seconds and stop the recording. The owner keeps the file and decides whether to attach it to the pull request.
9. Leave the app. The sound stops. Open it again. It says `state: running` and the pads play.

The test passes if all of this holds between reading A and reading B:

- The growth of `pad touches` equals the growth of `events queued` plus the growth of `pad refused`.
- `pad refused`, `events dropped` and `notes dropped` did not grow.
- The growth of `events queued` equals the growth of `notes started`.
- `active voices` is 0 in both readings and no pad is lit.
- `restarts` and `grid compositions` did not change.
- No hit was missing and no glitch was heard.

`voices stolen`, `xruns`, `touch delay ms` and `touch delays` are recorded and do not decide the result. If `xruns` grew without an audible glitch, note it.

If `pad touches` is lower in reading B than in reading A, the system relaunched the activity. Repeat from step 5.

If more than one in ten of the down events between the two readings had a delay of 8 ms or more, the main session reopens the decision on unbuffered dispatch with the owner. This check is coarse: the delays are whole milliseconds, and a frame of a 120 Hz screen is about 8 ms.

## Non-goals

- No change under `engine/`, `host/` or `scripts/`.
- No `@FastNative`, no `@CriticalNative` and no `RegisterNatives`.
- No unbuffered dispatch, no handling of move events, no slides and no aftertouch.
- No pressure, no haptics, no pad labels, no accessibility semantics and no pad colours per sound.
- No fix for the relaunch on a configuration change, and no `android:configChanges`.
- No change to when the stream opens and closes, to the poll interval or to the tone.
- No stored settings. The velocity mode starts as "position" on every launch.
- No reset button for the counters.
- No AddressSanitizer build of the app. The risk table asks for one for the JNI bridge. S2 did not have one either, and the new function holds no reference and makes no `JNIEnv` call. It stays open for a later contract.
- No Material library and no other new dependency.

## Known limits

- A plain JNI call is not free of waits: its return can wait while the runtime suspends threads, for example for a garbage collection. The device test shows the delay from the touch to the call, not the time of the call itself.
- The main thread also runs the poll every 500 ms, which builds strings. A touch that arrives then waits for it.
- A touch near the screen edge may be taken by a system gesture.
- The counters cannot tell whether the system delivered every touch. Listening and the screen recording cover that.
- An event that is queued in the moment a stream reports an error is discarded by the next `prepare` and counted as queued. The pass rule therefore asks for an unchanged `restarts`.
- No test and no step of the device test makes `AudioOutput::triggerPad` refuse a pad. Only the reviews cover that path.
- The debug build runs the engine without optimisation.

## Constraints

- Every new source file starts with the SPDX line. Docs and comments are in plain English with no em dashes. No Ableton marks in names.
- The app builds with JDK 21 from Android Studio and with the Android SDK that is already installed. Do not install software, and do not use a phone or an emulator.
- The Compose compiler plugin in the root `build.gradle.kts` sets the Kotlin version. Do not add a `buildscript` classpath entry.
- The native code builds with `-Wall -Wextra -Wpedantic -Werror`.
- Commits are small and use Conventional Commits messages.

## Gate

1. Local: `./gradlew :app:testDebugUnitTest` passes.
2. Local: `./gradlew :app:assembleDebug` passes with no warning from the Kotlin or the C++ compiler, and `scripts/check-16kb-alignment.sh` passes on the APK. A full rebuild of main printed no warning on 2026-12-29.
3. Local: `scripts/check-spdx-headers.sh` passes, and it counts the new files.
4. Local: `git diff --stat` against the commit that added this contract shows no change under `engine/`, `host/`, `scripts/` or `docs/contracts/`.
5. Local, with nothing committed and everything reverted afterwards: with the rows counted from the top instead of from the bottom, the unit tests fail. With the velocity floor changed from 0.25 to 0.3, the unit tests fail. With both reverted, they pass.
6. Local: a fresh `git clone` of the branch into a temporary directory reproduces gates 1 to 4.
7. The main session reads the whole diff and reruns gates 1 to 6 from a fresh clone.
8. CI, after the push: all jobs are green, and the log of the `app` job shows the unit tests.
9. The device test passes on the owner's phone, with the main session recording the log.
10. The owner reads `engine_bridge.cpp`, the changes to `AudioOutput` and the pointer handler, with a walkthrough from the main session.

Gates 7 to 10 are outside the hand-back. List them as not verified. If a CI job fails or the app does not start on the phone, the main session sends the log back, and that counts as a failed attempt.

## Evidence

Attach all of this to the hand-back:

- The branch name and the commit list.
- The exact commands run for gates 1 to 6 with the last lines of their output, including the number of unit tests.
- The JUnit version, where you checked it and its licence, the libraries it brings in, and the new rows in `THIRD_PARTY.md`.
- The documentation pages you read for the pointer input, with the lines the code relies on, including the one that names the clock of a change's time.
- How the lit mask clears on a cancel.
- Why the grid does not recompose on a touch or on a poll.
- A list of everything the new JNI function and `AudioOutput::triggerPad` call.
- The new rows in `docs/decision-log.md`.
- A list of everything that was not verified. Running the app is expected to be on it.
- Any deviation from this contract, with the reason.

## Escalation

Stop and report, without working around the problem, when a step fails twice, when a decision is needed that this contract does not make, when a fact in the section "Context" turns out to be wrong, when the grid cannot be kept from recomposing, or when finishing would need a change under `engine/` or a dependency other than JUnit 4.

## Remote

`origin` is `github.com/arcayne/padsketch`. Pull requests 1 to 4 are merged.

Work on the local branch `s5-pad-grid`, on top of the commit that adds this contract. Do not push, fetch, rebase or open a pull request, do not change any other branch, and do not change this contract.

The main session pushes the branch, opens the pull request, installs the build on the phone and sends back the results if anything fails there. It does each of these only when the owner says so.
