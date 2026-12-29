# Device test S2: Oboe tone

Goal: on one phone, the tone plays for five minutes with no audible glitch.

## Before you start

- Download the `app-debug` artifact from the latest green CI run on GitHub and unzip it. It
  contains `app-debug.apk`.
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
7. Leave the app. The tone must stop. Open the app again. The tone must be off.
   A click at the moment you leave while the tone plays is a known limit of this version: the
   stream closes before the fade-out has finished. It does not count as a glitch.

Optional: while the tone plays through headphones, unplug them. The tone must come back on the
speaker within about a second, and `restarts` must go up by one. On Android 17 or later the
stream may move to the speaker without a restart.

## Results

Use one row per run. "Output route" is speaker, wired headphones, USB or Bluetooth.

| Phone model | Android version | Output route | Audio API | Sample rate | Frames per burst | Sharing mode | MMAP | xruns at start | xruns at end | Glitches heard |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| OnePlus 10 Pro (NE2213) | 16 | Speaker | AAudio | 48000 | 192 | Shared | no | 0 | 0 | None |

Run of 2026-12-29 on the OnePlus 10 Pro: a debug build of commit a2a7213, built locally.
`restarts` was 0 at the end. The stream asked for exclusive sharing and was granted shared.

The test passes if no glitch was heard. If the xrun count went up without an audible glitch, it
still passes, but note it.
