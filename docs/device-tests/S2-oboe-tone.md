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

1. Open padsketch. The first line must read `padsketch engine 0.2.0`, and the text at the bottom
   must say `state: running`.
2. Note the stream properties in the results table, with the xrun count as "xruns at start".
3. Tap the large area. It turns green and the tone starts. Raise the volume until you hear the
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

The test passes if no glitch was heard, and if the tone came back and `restarts` went up after each
route change. The gap while the route changes does not count as a glitch. On Android 17 or later, a
change without a restart also passes if the tone moved to the new route. If the xrun count went up
without an audible glitch, the test still passes, but note it.
