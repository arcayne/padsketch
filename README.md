# padsketch

padsketch is an open-source music sketchpad for Android phones. The plan is a clip-based
sketchpad with a native C++ engine, a Kotlin and Jetpack Compose UI, and export of Sets that
open in Ableton Live and on Ableton Move.

**Status: pre-alpha skeleton.** The engine outputs silence and the app shows only the engine
version. There is nothing to make music with yet.

"padsketch" is a working name. The application ID and namespace `com.example.padsketch` are
placeholders and must change before any release.

## Layout

| Path | Contents |
| --- | --- |
| `engine/` | C++20 engine with no Android code in it |
| `app/` | Android app, which links the engine through JNI |
| `scripts/` | Checks that run locally and in CI |
| `docs/` | Decision log and delivery contracts |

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
UndefinedBehaviorSanitizer. To switch compilers, set `CXX` and configure again from scratch:

```sh
CXX=clang++-18 cmake --fresh --preset dev
```

## Build the app

You need JDK 21 and the Android SDK with these packages:

```sh
sdkmanager --install "ndk;30.0.16248370" "platforms;android-37.2" "cmake;3.31.5"
```

Then, from the repository root:

```sh
./gradlew :app:assembleDebug
scripts/check-16kb-alignment.sh app/build/outputs/apk/debug/app-debug.apk
```

The app supports Android 10 (API level 29) and later on arm64-v8a and x86_64.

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
