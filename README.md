# ToToYo - Anime Battle Royale

A 3D Android game. The game is C++17 with OpenGL ES 3.0, built as `libtotoyo.so`, inside a thin
Kotlin host that uses GameActivity.

**Current phase: 4 of 6.** The island now has loot in every house: a rifle, a pistol, ammo,
grenades, medkits and backpacks. Shooting has recoil, spread, reloading, aiming and hits on the
head. Until the bots arrive in phase 5, wooden targets near every place are there to shoot at.
This version also has sounds, new graphics and up to 144 pictures per second.

Things on the ground are picked up from a list. Without a backpack there is space for 80, with
level 1, 2 and 3 for 130, 180 and 250. A round needs 1, a drink 5, a grenade 10 and a medkit 15.
Backpacks come in eight designs, chosen in the lobby or on the backpack screen.

| Phase | Content |
| --- | --- |
| 1 | Triangle app and GitHub Actions APK build |
| 2 | Loading, title, lobby, matchmaking and game data download |
| 3 | Player movement, camera and island map |
| 4 | Weapons and loot, sounds, new graphics, 120+ FPS |
| 5 | Bots and safe zone |
| 6 | Polish and optimization |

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

`world_tests` walks into every house, climbs its stairs and tries to break through walls.
`battle_tests` checks weapons, loot, grenades and the sound mixer.
`play_tests` taps through every menu, jumps out of the plane, walks and saves a picture of each screen in `build-host/screens`.

## Frames per second

The app asks the phone for its fastest screen mode and uses it: 60, 90, 120, 144 or more.
**Settings > Frames per second** limits it to save battery. **Settings > Show FPS** shows the real
number. If it stays below the maximum, choose **Graphics > Low**. Some phones keep games at 60
until high refresh rate is turned on in the phone's display or game settings.

## Game data

The app offers a download with three painted lobby skies (9.4 MB). It comes from the release
`data-1` of the public repo `ToToYo-data` in the same GitHub account. `push-totoyo.sh` creates
that repo and uploads the file. The app installs only a file with the exact size and SHA-256
written in `data/gamedata.properties`.

To change the data: raise `VERSION` in `tools/build_data_pack.py`, run
`python3 tools/build_data_pack.py data`, copy the printed values into `data/gamedata.properties`,
and publish the new file. Never replace a file that is already published, because older apps
still expect it.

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
| `app/src/main/cpp/core` | Math, colors and timing |
| `app/src/main/cpp/audio` | Sound mixer |
| `app/src/main/cpp/render` | OpenGL ES drawing: light, shadows, sky, water, grass, text and panels |
| `app/src/main/cpp/scenes` | 3D models and the title and lobby worlds |
| `app/src/main/cpp/world` | The island, collisions, player movement and island drawing |
| `app/src/main/cpp/ui` | Buttons, menus and the touch controls of the match |
| `app/src/main/cpp/game` | Game flow, screens, match, weapons, loot, save file, game data |
| `app/src/main/cpp/platform` | Android window, input, sound output and main loop |
| `app/src/main/cpp/tests` | Tests that run on a computer |
| `app/src/main/kotlin` | Kotlin host and the downloader |
| `data` | Version and checksum of the game data |
| `tools` | Scripts that make the font file, the sounds and the game data |
| `scripts/check_apk.sh` | Checks the finished APK |
