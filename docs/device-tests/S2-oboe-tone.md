# Device test S2: Oboe tone

Goal: on one phone, the tone plays for five minutes with no audible glitch, and it comes back after
each of two changes of the output route.

## Before you start

- Download the `app-debug` artifact from the latest green CI run on GitHub and unzip it. It
  contains `app-debug.apk`. A local debug build of the same commit may be used instead.
- Install it with `adb install -r app-debug.apk`, or copy it to the phone and open it there.
  If Android refuses because the signatures differ, uninstall the old version first. Each CI run
  may sign with a different debug key.
- Close other apps that play sound, and turn on Do Not Disturb.
- **Set the media volume low.** The tone is a steady 440 Hz sine, which is unpleasant when loud,
  above all on headphones.

## Steps

1. Open padsketch. The first line must read `padsketch engine` and the engine version of the
   build, and the text at the bottom must say `state: running`.
2. Note the stream properties in the results table, with the xrun count as "xruns at start".
3. Tap the tone button. It turns green and the tone starts. Raise the volume until you hear the
   tone clearly.
4. Tap a few times to switch the tone off and on. There must be no click.
5. Leave the tone on and listen for five minutes. Do not touch the phone. The screen stays on.
   Write down the time of every click, dropout or change in the sound.
6. Note the xrun count again as "xruns at end", and check that `restarts` is still 0.
7. While the tone plays, change the output route twice. First connect a Bluetooth audio device, or
   plug in wired or USB headphones. Then disconnect or unplug it again. After each change the tone
   must come back on the new route within about a second, and `restarts` must go up, normally by
   one. Note the results in the second table. On Android 17 or later the stream may move to the
   other device without a restart.
8. Leave the app. The tone must stop. Open the app again. The tone must be off.
   A click at the moment you leave while the tone plays is a known limit of this version: the
   stream closes before the fade-out has finished. It does not count as a glitch.

## Results

Use one row per run. "Output route" is speaker, wired headphones, USB or Bluetooth.

| Phone model | Android version | Output route | Audio API | Sample rate | Frames per burst | Sharing mode | MMAP | xruns at start | xruns at end | Glitches heard |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| OnePlus 10 Pro (NE2213) | 16 | Speaker | AAudio | 48000 | 192 | Shared | no | 0 | 0 | None |

Run of 2026-12-29 on the OnePlus 10 Pro: a debug build of commit a2a7213, built locally.
`restarts` was 0 at the end. The stream asked for exclusive sharing and was granted shared.

Use one row per run of step 7. "Restarts before" is the count before the first change, and "Restarts
after" is the count after each of the two changes, for example "1, 2".

| Phone model | Android version | Commit of the build | Starting route | Connected route | Tone back after connecting | Tone back after disconnecting | Restarts before | Restarts after | Notes |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| OnePlus 10 Pro (NE2213) | 16 | a2a7213 | Speaker | Bluetooth earbuds | Not confirmed | Not confirmed | 0 | 1, 2 | Baseline before Amendment 2 |
| OnePlus 10 Pro (NE2213) | 16 | b809bb0 | Bluetooth | Speaker, then Bluetooth earbuds | Yes, see the note | Yes, see the note | Not read | Not read | Three route changes, see the note |

Runs of 2026-12-29 on the OnePlus 10 Pro, both with local debug builds. The main session recorded
the `padsketch` and audio log lines of both runs over adb.

- Build of a2a7213, before Amendment 2: the tester reported the three `restarts` counts and did not
  say whether the tone was heard after each change. In the log, a new stream was running on the new
  route 0.29 s and 0.25 s after the two changes. Both times a thread that Oboe created stopped and
  closed the old stream.
- Build of b809bb0, with Amendment 2: the run started on a Bluetooth route. The route then changed
  three times: to the speaker, to the Bluetooth earbuds and back to the speaker. The tester
  reported that the tone was on and that the behaviour was good, and did not report the `restarts`
  counts or the result of step 4. In the log, each change was reported as `ErrorDisconnected`, the
  main thread stopped and closed the old stream, and a new stream was open 31 ms, 45 ms and 34 ms
  after the warning. A new stream was running 0.45 s, 0.33 s and 0.08 s after the three changes.
  The log shows three restarts and no crash. The five-minute run was not repeated.
- In the second run the system relaunched the activity twice before the route changes, which
  stops the stream and switches the tone off. This is not part of the route change step.

The test passes if no glitch was heard, and if the tone came back and `restarts` went up after each
route change. The gap while the route changes does not count as a glitch. If the xrun count went up
without an audible glitch, the test still passes, but note it.
