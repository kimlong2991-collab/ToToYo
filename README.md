# ToToYo - Anime Battle Royale

A 3D Android game. The game is C++17 with OpenGL ES 3.0, built as `libtotoyo.so`, inside a thin
Kotlin host that uses GameActivity.

**Current phase: 6 of 6, version 0.10.0.** A match has you and 31 bots. Everybody meets on a waiting island with
a shooting range, then flies to the main island and drops as a falling star. The safe zone gets
smaller, and the last player or team wins. Bots look for weapons, hide, heal, stay in the zone and
follow their team. Solo, duo and squad work. The game is offline: all other players are bots.

Cars and motorcycles stand near every place and along the roads. Only the player drives, not the
bots. The radar on the small map shows enemies who shoot, or run nearby. Scopes with 2x, 4x and 6x
fit on the rifle. Crouching during a sprint slides.

Things on the ground are picked up from a list. Without a backpack there is space for 80, with
level 1, 2 and 3 for 130, 180 and 250. A round needs 1, a drink 5, a grenade 10 and a medkit 15.
Backpacks come in eight designs, chosen in the lobby or on the backpack screen.

There are 40 weapons, one for each category, in the sections AR, SMG, SR, DMR, SG, LMG, Pistol,
Melee, Special and Throw. The ARMORY in the lobby shows all of them. Every one lies on tables on the
waiting island to try. Weapons with a gold corner only come with falling stars.

About every 70 seconds a star falls from the sky and leaves a crate with red smoke. Go near it to
open it. Marks under the compass show enemies: orange feet for running, a red gun for shots.
Khmer Phum, a village with stilt houses and sugar palms, is in the south west of the island.

**Skins.** The SKINS button in the lobby opens pages for outfits, hair, weapons, blades, rides,
backpacks, pets, drop styles and skies. There are 16 finishes in four qualities. A finish that you
own can be put on one thing or on everything. Weapons can also carry an ornament.

**Heroes.** Every outfit is a hero with a story, an own light and an own sword: Dragon Warrior, Ice Sword Master,
Ice Guardian, Lotus Princess and seven more. Faces blink, look around and show feelings. Hair, ribbons,
sleeves and skirts move with springs. The skins screen shows front, side and back, and a finger turns
the hero freely.

**Lucky Draw.** It uses only coins from the game. There is no way to pay with real money. One draw
each day is free. The chances are on the screen: 62% rare, 28% epic, 8% legendary, 2% mythic, and a
legendary or better prize comes within 50 draws. Prizes that you already own give coins back.

| Phase | Content |
| --- | --- |
| 1 | Triangle app and GitHub Actions APK build |
| 2 | Loading, title, lobby, matchmaking and game data download |
| 3 | Player movement, camera and island map |
| 4 | Weapons and loot, sounds, new graphics, 120+ FPS |
| 5 | Bots and safe zone |
| 6 | Polish and optimization |

## Settings for a match

- **Settings > Bot players**: Easy, Normal or Hard.
- **Settings > Controls**: move every button, and change its size and opacity.
- **Settings > Reload style**: Classic, Flip or Spin.
- **Settings > Graphics**: Auto, Low, Medium or High. Auto measures the phone and finds the best by itself.
- **Settings > Home music**: music on the title and home screens.
- **Drop style** in the lobby: the color of your falling star.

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

`world_tests` walks into every house, climbs its stairs, tries to break through walls, drives
every vehicle and checks the path finding and the safe zone.
`battle_tests` checks weapons, loot, grenades and the sound mixer, and lets bots play whole matches.
`play_tests` taps through every menu, jumps out of the plane, walks and saves a picture of each screen in `build-host/screens`.

## Frames per second

The app asks the phone for its fastest screen mode and uses it: 60, 90, 120, 144 or more.
**Settings > Frames per second** limits it to save battery. **Settings > Show FPS** shows the real
number. **Graphics > Auto** lowers sharpness and detail until the number is reached, and raises them
again when there is power left. On a weak phone, choose **Graphics > Low** to fix it there. Some phones keep games at 60
until high refresh rate is turned on in the phone's display or game settings.

## Use your own 3D characters

The heroes are built in code. A model from Blender or another program can take the place of one:

1. Export it as **glTF 2.0 Binary (.glb)** with skin, animations and PNG pictures. No Draco or other compression.
   The character stands on the ground, looks along +Z in glTF (Blender's own export does this) and any size is fine.
2. Name the file like the outfit and put it into `app/src/main/assets/characters/`: `crimson.glb` (Dragon Warrior),
   `snow.glb` (Ice Sword Master), `azure.glb` (Ice Guardian), `lotus.glb` (Lotus Princess), `jade.glb`, `ink.glb`,
   `sakura.glb`, `gold.glb`, `captain.glb` or `phoenix.glb`. `mage.glb` (Fire Mage) is already there.
3. Clips are found by words in their names: idle, walk, run, sprint, jump, fall, land, crouch, slide, prone, swim,
   ride, aim, attack, switch, reload, hit, death, victory. A missing clip uses the nearest one.
4. Used: up to 256 bones, 4 bones for each point, base color, metal and rough, normal map, glow color, holes by alpha.
   Meshes whose names end with `_LOD1` or `_LOD2` are for the distance.

Use only models that you made or that are CC0, and add them to `CREDITS.md`. A file that cannot be used is
written to the Android log, and the built-in hero stays. Bots always use the built-in heroes.

The Fire Mage started as a frozen 3D model without bones. `tools/rig_fire_mage.py` cuts the staff off, sorts body,
sleeves and robe, and ties them to the game's own 38 bones, named `totoyo.<bone>`, and `totoyo.staff`. A file with
these names needs no clips: it uses every movement of the game. Her hair is part of the model, so the hair
choice does not change it.

## Run the game on a Linux PC

    sudo apt-get install cmake g++ ninja-build libegl-dev libgles-dev libx11-dev
    cmake -S app/src/main/cpp -B build-pc -G Ninja -DCMAKE_BUILD_TYPE=Release -DTOTOYO_PC=ON
    cmake --build build-pc --target totoyo_pc
    ./build-pc/totoyo_pc app/src/main/assets .

The mouse is the finger. In a match: WASD move, the right mouse button looks around, F fire, E aim, Space jump,
C crouch, Z lie down, R reload, G grenade, Shift sprint, Tab backpack, V drive, Esc back. Sound needs `aplay`.
For the painted skies, put `totoyo-data-1.pak` beside the save file. There is no Windows program yet; WSL with a
screen (WSLg) runs this one.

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
| `app/src/main/cpp/character` | Heroes: bones, face, hair, clothes, their shaders, and the .glb importer |
| `app/src/main/cpp/render` | OpenGL ES drawing: light, shadows, sky, water, grass, effects, painted textures, text and panels |
| `app/src/main/cpp/scenes` | 3D models and the title and lobby worlds |
| `app/src/main/cpp/world` | Both islands, collisions, player movement, vehicles, path finding and the safe zone |
| `app/src/main/cpp/ui` | Buttons, menus and the touch controls of the match |
| `app/src/main/cpp/game` | Game flow, screens, match, bots, weapons, loot, save file, game data |
| `app/src/main/cpp/platform` | Android window, input, sound output and main loop. `pc` holds the Linux version |
| `app/src/main/cpp/tests` | Tests that run on a computer |
| `app/src/main/kotlin` | Kotlin host and the downloader |
| `data` | Version and checksum of the game data |
| `tools` | Scripts that make the font file, the sounds, the painted textures and the game data |
| `scripts/check_apk.sh` | Checks the finished APK |
