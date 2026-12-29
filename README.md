# padsketch

padsketch is an open-source music sketchpad for Android phones. The plan is a clip-based
sketchpad with a native C++ engine, a Kotlin and Jetpack Compose UI, and export of Sets that
open in Ableton Live and on Ableton Move.

**Status: pre-alpha.** The app plays a test tone through a low-latency audio stream and shows
the properties of that stream. There is nothing to make music with yet.

"padsketch" is a working name. The application ID and namespace `com.example.padsketch` are
placeholders and must change before any release.

## Layout

| Path | Contents |
| --- | --- |
| `engine/` | C++20 engine with no Android code in it |
| `host/` | Desktop program that renders the engine and compares it with golden files |
| `app/` | Android app, which links the engine through JNI |
| `scripts/` | Checks that run locally and in CI |
| `docs/` | Decision log, delivery contracts and device tests |

## Build and test the engine

You need CMake 3.28 or later, Ninja, and gcc 13 or clang 18. The first configure step
downloads doctest from GitHub.

```sh
cd engine
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
```

Use the `asan-ubsan` preset to run the same tests with AddressSanitizer and
UndefinedBehaviorSanitizer, and the `tsan` preset to run them with ThreadSanitizer. The `tsan`
preset runs in CI with clang 22:

```sh
cmake --preset tsan
cmake --build --preset tsan
ctest --preset tsan
```

To switch compilers, set `CXX` and configure again from scratch:

```sh
CXX=clang++-18 cmake --fresh --preset dev
```

## Check the golden renders

The host in `host/` renders two fixed patterns with the engine on the desktop and compares them
with the files in `host/golden/`: `tone` switches the test tone, and `pads` plays pad events. The
host needs the same tools as the engine. The tests include both golden checks:

```sh
cd host
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
```

To run only the golden checks and see the largest differences:

```sh
./build/dev/padsketch_host check tone golden/tone-pattern.wav
./build/dev/padsketch_host check pads golden/pad-pattern.wav
```

The `asan-ubsan` preset works as in the engine. The `rtsan` preset runs the same tests with
RealtimeSanitizer and also checks that it reports a planted violation. It needs clang 20 or later
with its runtime library, and it runs in CI.

Never regenerate a golden file to make a test pass. When a contract asks for a new one, render
it with the `dev` build and update [host/golden/README.md](host/golden/README.md):

```sh
./build/dev/padsketch_host render pads golden/pad-pattern.wav
```

## Build the app

You need JDK 21 and the Android SDK with these packages:

```sh
sdkmanager --install "ndk;30.0.16248370" "platforms;android-37.2" "cmake;3.31.5"
```

Then, from the repository root, run the unit tests, build the debug APK and check it:

```sh
./gradlew :app:testDebugUnitTest
./gradlew :app:assembleDebug
scripts/check-16kb-alignment.sh app/build/outputs/apk/debug/app-debug.apk
```

The app supports Android 10 (API level 29) and later on arm64-v8a and x86_64.

The first build downloads the Oboe source from GitHub. To build offline, unpack the Oboe release
named in [THIRD_PARTY.md](THIRD_PARTY.md) and point CMake's `FETCHCONTENT_SOURCE_DIR_OBOE` at it.
Add this to `defaultConfig` in `app/build.gradle.kts`, and do not commit it:

```kotlin
externalNativeBuild {
    cmake {
        arguments += "-DFETCHCONTENT_SOURCE_DIR_OBOE=/path/to/oboe-1.11.2"
    }
}
```

CMake does not check the hash of a local copy.

## Try the tone

Install the debug APK, turn the volume down and open the app. Tap the large area to start the
tone, and tap it again to stop. The text below it shows what kind of audio stream the phone
granted. The tone stops when you leave the app. To test a phone properly, follow
[docs/device-tests/S2-oboe-tone.md](docs/device-tests/S2-oboe-tone.md).

## Licence

padsketch is licensed under the GNU General Public License, version 3 or any later version
(`GPL-3.0-or-later`). See [LICENSE](LICENSE). Dependencies and their licences are listed in
[THIRD_PARTY.md](THIRD_PARTY.md).

## Independence

padsketch is an independent project. It is not affiliated with, sponsored by or endorsed by
Ableton. Ableton, Live and Move are named here only to describe compatibility.

## Name and logo

The licence covers the code, not the project's name or any future logo. If you distribute a
modified version, please give it a different name, logo and application ID, so that users can
tell the two apart. Saying that your version is based on padsketch is fine.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md). Outside code contributions are paused for now.
