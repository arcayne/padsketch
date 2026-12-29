# Device test S5: Pad grid

Goal: on one phone, fast two-hand rolls play with no dropped or stuck notes.

The owner runs this test with the main session, on a debug build.

## Before you start

- Install the debug APK. [S2-oboe-tone.md](S2-oboe-tone.md) says where to get it and how.
- Turn off auto-rotate and lay the phone flat on a table. A rotation relaunches the activity, which
  stops the audio.
- Turn on Do Not Disturb.
- Turn off multi-finger system gestures, if the phone has any, for example a three-finger
  screenshot.
- Use the speaker or wired headphones, and do not change the route during the test.

## Steps

1. Open padsketch. The first line reads `padsketch engine` and the engine version of the build,
   which is 0.3.0 for contract S5. The info text says `state: running`. Note the stream properties
   and `prepare us`.
2. Tap each pad once, from the bottom left to the top right, row by row. There are 16 sounds and the
   pitch rises. Each pad lights while a finger is on it.
3. In the position mode, tap one pad near its top edge and near its bottom edge. The top is louder.
   Switch to the fixed mode and tap the same two places. They are equally loud. Stay in the fixed
   mode.
4. Put four fingers on four pads at the same moment. Four sounds start together.
5. Wait one second in silence. Take reading A: all lines of the info text down to `prepare us`, with
   the text scrolled to its top. A reading is a screenshot, taken by the owner or by the main
   session over adb.
6. Play two-hand rolls as fast as you can for 20 seconds on two pads, then for 20 seconds on two
   other pads. Then tap with all ten fingers on many pads for 10 seconds. Listen: every hit sounds,
   and nothing keeps sounding after you stop.
7. Wait one second in silence. Take reading B.
8. Start the system screen recorder with device audio. Note whether `restarts` or the stream
   properties changed. Play rolls for 10 seconds and stop the recording. The owner keeps the file
   and decides whether to attach it to the pull request.
9. Leave the app. The sound stops. Open it again. It says `state: running` and the pads play.

If `pad touches` is lower in reading B than in reading A, the system relaunched the activity. Repeat
from step 5.

## Pass rule

The test passes if all of this holds between reading A and reading B:

- The growth of `pad touches` equals the growth of `events queued` plus the growth of `pad refused`.
- `pad refused`, `events dropped` and `notes dropped` did not grow.
- The growth of `events queued` equals the growth of `notes started`.
- `active voices` is 0 in both readings and no pad is lit.
- `restarts` and `grid compositions` did not change.
- No hit was missing and no glitch was heard.

`voices stolen`, `xruns`, `touch delay ms` and `touch delays` are recorded and do not decide the
result. If `xruns` grew without an audible glitch, note it.

If more than one in ten of the down events between the two readings had a delay of 8 ms or more, the
main session reopens the decision on unbuffered dispatch with the owner. This check is coarse: the
delays are whole milliseconds, and a frame of a 120 Hz screen is about 8 ms.

## Results

Use one row per run. "Output route" is speaker or wired headphones. "Steps 2, 3, 4 and 9" says
whether each of them went as described. "Step 8" says what changed when the screen recorder started.

| Phone model | Android version | Commit of the build | Output route | Audio API | Sample rate | Frames per burst | Sharing mode | MMAP | prepare us | Steps 2, 3, 4 and 9 | Step 8 | Missing hits or glitches heard | Result |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
|  |  |  |  |  |  |  |  |  |  |  |  |  |  |

Use one copy of this table per run.

| Line | Reading A | Reading B | Growth |
| --- | --- | --- | --- |
| `pad touches` |  |  |  |
| `pad refused` |  |  |  |
| `touch delay ms` |  |  |  |
| `touch delays` |  |  |  |
| `grid compositions` |  |  |  |
| `state` |  |  |  |
| `xruns` |  |  |  |
| `restarts` |  |  |  |
| `events queued` |  |  |  |
| `events dropped` |  |  |  |
| `notes started` |  |  |  |
| `voices stolen` |  |  |  |
| `notes dropped` |  |  |  |
| `active voices` |  |  |  |
| `prepare us` |  |  |  |
