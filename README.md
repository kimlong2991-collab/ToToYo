# ToToYo - Anime Battle Royale

A 3D Android game. The game is C++17 with OpenGL ES 3.0, built as `libtotoyo.so`, inside a thin
Kotlin host that uses GameActivity.

**Current phase: 1 of 6.** The app draws one turning triangle that glows while you touch it.

| Phase | Content |
| --- | --- |
| 1 | Triangle app and GitHub Actions APK build |
| 2 | Loading, title, lobby, matchmaking and game data download |
| 3 | Player movement, camera and island map |
| 4 | Weapons and loot |
| 5 | Bots and safe zone |
| 6 | Sound, polish and optimization |

## Get the APK from GitHub

1. Push this folder to a GitHub repository. `.github`, `gradlew` and `app` must be at the top level.
2. Open the **Actions** tab, then the newest **Android** run. Wait for the green check.
3. Under **Artifacts**, download `ToToYo-debug-apk` and unzip it to get `ToToYo-debug.apk`.
4. Open the APK on the phone and allow installing from that app when Android asks.

To start a build by hand: **Actions > Android > Run workflow**.

The phone needs Android 8.0 or newer and OpenGL ES 3.0.

## Build on a computer

Needs JDK 17 and the Android SDK with `platforms;android-36`, `build-tools;36.0.0`,
`cmake;3.22.1` and `ndk;28.2.13676358`.

    ./gradlew assembleDebug

The APK is written to `app/build/outputs/apk/debug/app-debug.apk`.

## Run the C++ tests (Ubuntu)

    sudo apt-get install cmake g++ ninja-build libegl-dev libgles-dev libegl-mesa0 libgl1-mesa-dri
    cmake -S app/src/main/cpp -B build-host -G Ninja
    cmake --build build-host
    ctest --test-dir build-host --output-on-failure

`render_tests` saves its picture as `build-host/triangle.ppm`.

## Signed release build (optional)

Create a key once and keep a safe copy. Without the same key you cannot update a released app.

    keytool -genkeypair -v -keystore totoyo-release.jks -alias totoyo -keyalg RSA -keysize 4096 -validity 10000
    base64 -w 0 totoyo-release.jks

In GitHub open **Settings > Secrets and variables > Actions** and add:

| Secret | Value |
| --- | --- |
| `TOTOYO_KEYSTORE_BASE64` | The long text printed by `base64` |
| `TOTOYO_KEYSTORE_PASSWORD` | The keystore password |
| `TOTOYO_KEY_ALIAS` | `totoyo` |
| `TOTOYO_KEY_PASSWORD` | The key password (the same as the keystore password for a new key) |

The next run also uploads `ToToYo-release-apk`. Never commit the `.jks` file.

## Folders

| Path | Content |
| --- | --- |
| `app/src/main/cpp/core` | Math and timing, no Android code |
| `app/src/main/cpp/render` | OpenGL ES drawing |
| `app/src/main/cpp/platform` | Android window, input and main loop |
| `app/src/main/cpp/tests` | Tests that run on a computer |
| `app/src/main/kotlin` | Kotlin host |
| `scripts/check_apk.sh` | Checks the finished APK |
