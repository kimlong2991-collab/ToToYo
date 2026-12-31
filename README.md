# ToToYo - Anime Battle Royale

A 3D game for Android, and for iPhone and iPad. The game is C++17 with OpenGL ES 3.0. On Android it is built as `libtotoyo.so`, inside a thin
Kotlin host that uses GameActivity. On iPhones a thin Objective-C++ host runs the same code.

**Version 0.39.0.** A match has 32 fighters: real players and bots, or you and 31 bots. Everybody meets on a waiting island with
a shooting range, then flies to the main island and drops as a falling star. The safe zone gets
smaller, and the last player or team wins. Bots look for weapons, hide, heal, stay in the zone and
follow their team. Solo, duo and squad work.

**Online.** With the server from the folder `server` the game has accounts, player IDs, friends (300 at most), invitations and
parties, events, sales, seasons, diamond packs and an admin page. Money, prizes and rank points are then decided by the server.

**Knocked down.** In duo and squad nobody is out at once while a friend still stands. The hero kneels, the player can only look around, and a red rest of
health runs out in 45 seconds. A friend who stays close for 5 seconds helps up again; bots do that too. When nobody stands any more, the whole team is out.
Who is out can watch the friends. If they win, everybody of the team wins, and the points of all are shown together.

**Friends.** Invite, delete and block, and a list of everybody from the last match, to add or block them. Blocked players cannot write, speak or ask.

**No code needed.** The admin page is made for a phone. It has moving ads of new skins at the start, slides for the lobby, the loading picture, a lucky wheel, lucky boxes, a skin maker that takes
colors from any picture, an upload for zips that finds the place of pictures, 3D models and skin code by itself, a 3D view of all skins and clothes
like in the game, and the CPU, RAM, storage and bandwidth of the VPS.

**First weapon.** After the jump from the ship everybody has a rifle with 120 bullets. The button WEAPON in the lobby chooses what the hero holds there; a normal rifle is also the first weapon of the match.

**New guns without a new app.** The **Gun maker** of the admin page makes a weapon from any GLB model: right size, light for phones, with a magazine for the reload and with flames. Lucky
boxes take own pictures and nine kinds of moving things, slides take moving light. All of it reaches the phones with Publish.

**Own effects as code.** In the **Effect studio** of the admin page you write small GLSL programs for skins, clothes, weapons, the wheel and the boxes. The page
shows the effect at once, tells the line of a mistake and how much work it is for a phone. There are ten examples to start from. The app gets them as data, without a
new APK. A wheel can also change its shape, its colors and the way it turns; a box can be a chest, a lantern, a lotus, a dragon egg, a crystal, the temple of Angkor, a chest of the Naga or your own picture.

**Anti-cheat.** The server checks movement, speed, damage, range, rate of fire, skins and the clock of the phone. The app tells the server its signing key and if
known cheat tools are loaded. Strange things give points; the page **Anti-cheat** shows them, and the server can throw out or ban by itself. A phone can always be
changed by its owner, so no app is safe for 100 %.

**Target.** Touch the large map to set a target. It is on both maps, on the compass and in the world, and the team sees it. On the ship, RANDOM PLACE chooses a house and the hero
flies there by itself. The zone is somewhere else in every match: violet waits, orange closes, green comes next.

**Real players.** With an account START looks for other players of about the same rank on the same map and team size. All meet on the
waiting island for 25 seconds, and bots fill the free places. The bots are stronger in higher ranks. A party plays as one team. The ping and the pictures per second are at the bottom of the screen. Who loses the connection has 25 seconds to come back. Every phone moves its own fighter, one phone moves the
bots, and the server passes everything on, checks speed, shots and damage for what is possible, and decides place and prizes.

**Maps.** Lighthouse Island and the large Haunted Forest are in the app. The Forest is more than one kilometer wide, with thick woods,
three mansions with three floors and a haunted house with rooms on four floors. More maps come as downloads.

Without a server, or as a guest, everything is saved on the phone and works offline, after the first start has got the game data.

**Small app.** The APK has only the program, the letters and one start picture. Characters, textures, sounds, maps and pictures are
only on your own game server. The first start downloads them (about 70 MB). Nothing of the game data is on GitHub.

**After a knockout** a card shows who did it, with what, from how far, and the health that was left. WATCH follows that player, then
others. In matches with real players only the own team can be watched as long as it is still fighting.

**Team.** Duo and Squad show who is in it (`DUO 2/2`) and free places to invite a friend. In a match the health of the team is beside the map.

**Turtles.** Giant turtles with six legs stand near every place and along the roads: RIDE to climb on, the stick to ride. They run
up to 80 km/h, climb over low things and swim through rivers. Only players ride, not the bots. The radar on the small map shows enemies who shoot, or run nearby. Crouching during a sprint slides.

**Scopes.** x1 to x8. While aiming you see with the eyes of the hero, with the gun in front of you. x1 is an open sight with a red ring. x2 to x8 are scopes with a
large round glass; the world around it is out of focus. Every scope has to be found, also x1. It goes on the gun by itself, and in the backpack it can be put on, taken off or moved to the other gun.
Things that no gun of yours can use are red with a "no" sign. Submachine guns take up to x3, rifles up to x6, sniper rifles up to x8. Small buttons beside the glass change between the scopes in the bag.

**Sensitivity and camera.** Settings > Camera: turning speed for looking around, aiming and every group of scopes, the distance of the camera
and how wide it sees.

**Run lock.** Push the stick far up: a lock appears above it. Let go on the lock and the hero keeps running. A touch on the stick stops it.

**Grenades.** The grenade button takes one into the hand. Hold FIRE: the longer, the farther it flies, and the ring and the meters show how far.
Let go to throw. A tap drops it near.

**Mekong River.** A wide river cuts every map from the north to the south. Three stone bridges with naga heads cross it, and long wooden boats
lie at its banks: BOAT to get in, the stick to drive, also out of the water. Bots take the bridge or swim.

**Doors.** Houses have doors. OPEN and CLOSE stand beside a near one. Some shots, a shotgun or an explosion break it. Bots open them too.

**Glass.** Bullets, explosions and jumps break windows. A broken window is a way in.

Things on the ground are picked up from a list. Rounds for the gun in the hands are green there, rounds for the other guns blue. With
**Smart auto pick** in the settings useful things come into the bag by themselves. The bar on the bag goes from 0 to 100%, red when it is full.
**Aim** in the settings: Normal is without any help, 10% and 20% turn the view that small part of the way to an enemy near the middle.
 Without a backpack there is space for 80, with
level 1, 2 and 3 for 130, 180 and 250. A round needs 1, a drink 5, a grenade 10 and a medkit 15.
Backpacks come in eight designs, chosen in the lobby or on the backpack screen.

You carry three guns, two large ones and a pistol, and a blade.
There are 40 weapons, one for each category, in the sections AR, SMG, SR, DMR, SG, LMG, Pistol,
Melee, Special and Throw. The ARMORY in the lobby shows all of them. Every one lies on tables on the
waiting island to try. Weapons with a gold corner only come with falling stars.

About every 70 seconds a star falls from the sky and leaves a crate with red smoke. Go near it to
open it. Marks under the compass show enemies: orange feet for running, a red gun for shots.
Khmer Phum, a village with stilt houses and sugar palms, is in the south west of the island.

A street of large violet flower trees runs from Market Town to Lighthouse Point. Pink ones stand on the way to
Sunny Farm and Lotus Lake. Lotus Lake lies north of the town, with lotus on the water. Tulips grow in fields and
along the streets. Petals fall below the trees and lie on the ground.

**Skins.** The WARDROBE button in the lobby opens pages for clothes, hair, weapons, blades, rides,
backpacks, drop styles and skies. There are 21 finishes in four qualities. A finish that you
own can be put on one thing or on everything. Weapons can also carry an ornament.

**Characters.** There are two, and the wardrobe changes between them. The man has short hair, a jacket over
trousers, eleven clothes and nine hair colors, or he is the Angkor Sun Warrior with a gold crown, long hair and a naga sword. The woman is Snow Angel with cat ears, wings and a tail, or the
Fire Mage with a hood, a robe of flames and a black staff. Each has own clothes, hair colors are for the man; guns, blades, backpacks and vehicles are for both. A finger turns the character freely.

**AK-47 Golden Naga and QBZ Moon Lotus.** Two gun skins with an own body for all five rifles of the section AR. On other
things they are a finish. They come only from the Lucky Draw.

**Dragon Light.** Fire, Ice and Gold Dragon Light are gun skins with a dragon of light that winds around the gun. With
every shot a second one leaps out of the barrel. They are not for sale: they come only from the Lucky Draw.

**Rank and seasons.** Every match gives points: up to 40 for the place, 5 for each knockout, 20 for a win. The ladder goes
Bronze, Silver, Gold, Platinum, Diamond, Master and Grand Master with three steps each, then Legendary and Conqueror. From Gold on
a match costs points, so a bad one can take some away. Higher ranks have more light around their badge. A season lasts
60 days, or as long as a download says. At its end there are diamonds for the best rank, and everybody starts two ranks lower.
Five titles wait on the rank page.

**Diamonds.** They buy special clothes, skins and backpacks in the DIAMOND SHOP and pay for the Diamond Draw. They come from the daily
gift, wins, new ranks, titles and seasons. With a server the admin
can also sell packs: a player orders a pack, pays outside of the game, and the admin confirms the money by hand.

**Lucky Draw.** It costs coins or diamonds. With a server the admin sets the prices and chances. One draw
each day is free. The chances are on the screen: 62% rare, 28% epic, 8% legendary, 2% mythic, and a
legendary or better prize comes within 50 draws. Prizes that you already own give coins back.

| Phase | Content |
| --- | --- |
| 1 | Triangle app and GitHub Actions APK build |
| 2 | Loading, title, lobby, matchmaking and downloads |
| 3 | Player movement, camera and island map |
| 4 | Weapons and loot, sounds, new graphics, 120+ FPS |
| 5 | Bots and safe zone |
| 6 | Polish and optimization |

## Dance and talk

The four small buttons beside the stick (you can move them in **Settings > Controls**):

| Button | What it does |
|---|---|
| Message | Write to ALL or TEAM, or send a ready message with one touch. MUTE is on the same page |
| Dancer | Choose one of 8 dances. Moving, firing or a hit ends it |
| Microphone | ALL (players within 160 meters), TEAM or OFF. It is always off when a match starts |
| Speaker | Whose voices you hear: ALL, TEAM or OFF |

Messages and voices need a login and other real players. The phone asks for the microphone when you turn it on for the first time.
If you said no by mistake: phone settings > Apps > ToToYo > Permissions > Microphone. The server passes voices on and never keeps them.
Each speaker needs about 8 kilobytes a second. Letters are A to Z, numbers and signs; Khmer letters are not in the font of the game yet.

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

## iPhone and iPad

The iPhone app is built only by [codemagic.io](https://codemagic.io), with `codemagic.yaml`. GitHub builds only the Android app.

**Once:**

1. Open codemagic.io and log in with GitHub. Stay on the personal account: teams have no free minutes.
2. **Add application > GitHub > Install GitHub App**, choose the repo `ToToYo`, project type **iOS App** (or Other), **Finish: Add application**.
3. **Account settings > API token > Show**. Keep this token like a password.

**Each time:**

    bash push-totoyo.sh ios

It asks for the GitHub token and the Codemagic token, pushes the code, starts the build, waits, and saves `ToToYo-ios.ipa` in Downloads. If the build
fails, it saves the log as `totoyo-ios-log.txt`. `ios get` only fetches the last build. `ios again` builds the code on GitHub once more. Both need only the
Codemagic token. Without the script: open the app on codemagic.io, **Start new build**, workflow **ToToYo iPhone**.

- A personal account has 250 free minutes each month on the Mac mini M2 (December 2026). Nothing is built by itself, so none are lost.
- The app needs iOS 15 or newer: iPhone 6s and later. Players of iPhones and Android phones meet in the same matches.
- **Install.** `ToToYo-ios.ipa` has no signature of Apple. Sideloadly or AltStore (with a computer) or ESign (on the phone) sign it with an Apple ID or a
  certificate and install it. With a free Apple ID the app runs for 7 days, then it must be signed again. The coins stay on the server.
- **Own certificate.** With an Apple Developer account: on codemagic.io open the app, **Environment variables**, and make the group `ios_signing` with three
  variables, all marked **Secret**: `TOTOYO_IOS_P12_BASE64` (the certificate as .p12, as base64), `TOTOYO_IOS_P12_PASSWORD`, `TOTOYO_IOS_PROFILE_BASE64` (the
  .mobileprovision file, as base64). Then `bash push-totoyo.sh ios signed` makes `ToToYo-ios-signed.ipa`. An ad-hoc profile must name the iPhones. Never put
  these files into the repo.
- **Problems.** The app writes `totoyo-log.txt`, and `totoyo-log-before.txt` from the start before. They are in the app **Files > On My iPhone > ToToYo**.
- **Not on iPhones:** the update screen for the app itself, because only Apple may install apps there. Skins, maps and pictures update like on Android.
  The App Store has its own rules for selling diamonds, and this build is not made for it.
- The signature of an iPhone app belongs to the one who installs it, so the server cannot check it. See **Anti-cheat** in the admin page.

The program is built by CMake alone, there is no Xcode project: `scripts/build_ipa.sh` puts it together with `ios/Info.plist`, `ios/icons` and the assets.
`codemagic.yaml` asks for Xcode 26.6, because newer ones want apps to be started in another way.

## Build on a computer

Needs JDK 17 and the Android SDK with `platforms;android-36`, `build-tools;36.0.0`,
`cmake;3.22.1` and `ndk;28.2.13676358`.

    ./gradlew assembleDirectDebug

The APK is written to `app/build/outputs/apk/direct/debug/app-direct-debug.apk`.

## Run the C++ tests (Ubuntu)

    sudo apt-get install cmake g++ ninja-build libegl-dev libgles-dev libegl-mesa0 libgl1-mesa-dri
    cmake -S app/src/main/cpp -B build-host -G Ninja
    cmake --build build-host
    ctest --test-dir build-host --output-on-failure

With the folder `content` beside `app` the tests also play the whole game. Without it (like on GitHub) they check the code only.

`world_tests` walks into every house, climbs its stairs, tries to break through walls, drives
every vehicle and checks the path finding and the safe zone.
`battle_tests` checks weapons, loot, grenades and the sound mixer, and lets bots play whole matches.
`play_tests` taps through every menu, jumps from the sky ship, walks and saves a picture of each screen in `build-host/screens`.

## Frames per second

The app asks the phone for its fastest screen mode and uses it: 60, 90, 120, 144 or more.
**Settings > Frames per second** limits it to save battery. **Settings > Show FPS** shows the real
number. **Graphics > Auto** lowers sharpness and detail until the number is reached, and raises them
again when there is power left. What is behind walls is not drawn at all (`render/occlusion.*`), so rooms are as fast as fields. On a weak phone, choose **Graphics > Low** to fix it there. Some phones keep games at 60
until high refresh rate is turned on in the phone's display or game settings.

## The server

`server/README.md` explains the installation on a VPS, the admin page and the protection. The app reads the
address of the server from `app/src/main/assets/server.txt`. This changes it and lets GitHub build a new app:

    bash push-totoyo.sh server play.example.com

`ToToYo-data`, the public repo of older versions, is not used any more: `bash push-totoyo.sh delete-data` deletes it.

## Use your own 3D characters

The man is built in code, the woman is `characters/female.glb` of the game data. A model from Blender or another program can take the place of one:

1. Export it as **glTF 2.0 Binary (.glb)** with skin, animations and PNG pictures. No Draco or other compression.
   The character stands on the ground, looks along +Z in glTF (Blender's own export does this) and any size is fine.
2. Name the file `male.glb` or `female.glb` and upload it as `characters/female.glb` in the admin page (Files & update). It then shows its own
   clothes and hair, whatever is chosen in the skins.
3. Clips are found by words in their names: idle, walk, run, sprint, jump, fall, land, crouch, slide, prone, swim,
   ride, aim, attack, switch, reload, hit, death, victory. A missing clip uses the nearest one.
4. Used: up to 256 bones, 4 bones for each point, base color, metal and rough, normal map, glow color, holes by alpha.
   Meshes whose names end with `_LOD1` or `_LOD2` are for the distance.

Use only models that you made or that are CC0, and add them to `CREDITS.md`. A file that cannot be used is
written to the Android log, and the built-in character stays. Bots use the same woman, in simpler forms.

A model without clips can use every movement of the game, if its joints have the names of the game's own bones:
`totoyo.hips`, `totoyo.chest`, `totoyo.head` and so on, as listed in `character/gltf_character.cpp`.
Snow Angel was made this way from a dense figure without bones: `tools/simplify.cpp` makes it lighter and
`tools/rig_angel.py` adds bones, three forms, longer clothes and the painted face.
`tools/build_dragon_gun.py` builds the Khmer Dragon rifle (`models/khmerdragon.glb`) from its picture.
`tools/rig_warrior.py` does the same for clothes with an own body (`characters/angkor.glb`): it also takes the sword out of
the hand (joint `totoyo.sword`, mesh name with `Weapon`) and turns gold into metal.

## Run the game on a Linux PC

    sudo apt-get install cmake g++ ninja-build libegl-dev libgles-dev libx11-dev
    cmake -S app/src/main/cpp -B build-pc -G Ninja -DCMAKE_BUILD_TYPE=Release -DTOTOYO_PC=ON
    cmake --build build-pc --target totoyo_pc
    ./build-pc/totoyo_pc app/src/main/assets .

The mouse is the finger. In a match: WASD move, the right mouse button looks around, F fire, E aim, Space jump,
C crouch, Z lie down, R reload, G grenade, Shift sprint, Tab backpack, V drive, Esc back. Sound needs `aplay`.
The game data comes from the folder `content` of `ToToYo-server.zip`: copy it beside `app`. For the downloaded skins and maps too, run
`bash scripts/make_content.sh out` and copy `out/phone` to a folder `content` beside the save file. There is no Windows program yet; WSL with a
screen (WSLg) runs this one.

## New skins and maps without a new app

Everything that is not program code comes as a download: textures, sounds, characters, skins, clothes, maps, skies and pictures.
`app/src/main/assets/needed.txt` names the files without which the game cannot start. The first start gets them.
`ToToYo-server.zip` brings the data to the server in its folder `content`. `server/CONTENT.md` explains how to make more.

How it works:

1. The admin page of the server publishes. Every file gets the name `<sha-256>.bin`, and the list `content-1.txt` a new, higher number.
2. The app reads `https://SERVER/content/content-1.txt` at the start. If the number is new, the UPDATE window shows the news and the size.
   Only files that are not on the phone yet are downloaded. A download can pause and continues later.
3. The new list is used after every file has the right size and SHA-256. The game loads once more, and the new things are there.

An update holds only data, never program code. Things that an app version does not know are left out. A new kind
of movement, weapon or button still needs a new app. If the game stops twice while it loads an update, it starts without it.

`bash scripts/make_content.sh OUTPUT` checks the folder `content` on a computer and writes the same files.

## Signed release build

Run this once, on a phone in Termux or on a computer:

    pkg install openjdk-17 gh
    bash scripts/make_keystore.sh

It makes a signing key in `~/totoyo-keys` with a strong random password, and stores it in the repo as four encrypted
GitHub secrets (`TOTOYO_KEYSTORE_BASE64`, `TOTOYO_KEYSTORE_PASSWORD`, `TOTOYO_KEY_ALIAS`, `TOTOYO_KEY_PASSWORD`).
From then on every run also uploads `ToToYo-release-apk` and `ToToYo-play-aab`.

## New versions of the app

There are two kinds of the app with the same game. Both show the same update screen.

| | From your own server | From Google Play |
| --- | --- | --- |
| File from GitHub | `ToToYo-release-apk` | `ToToYo-play-aab` |
| Where to put it | Admin page > App update | Play Console > your app > release |
| Who asks the player | Android, before each install | Google Play |
| Code | `app/src/direct` | `app/src/play` |

Rules of Android that nobody can change:

- An update needs the **same signing key** and a **higher build number**. The build number is the number of the GitHub run, so it grows by itself. Keep the keystore safe: without it no update is possible.
- The debug app and the release app are two different apps. Give players the release app only.
- The first version with this screen must be installed by hand once.
- The update from Google Play works only when the game was installed from Google Play. To try it, use the internal testing track.
- If Google makes its own signing key for the store, the app from the store and the APK cannot replace each other.
- Google Play has its own rules for selling diamonds: apps from the store must use Google Play Billing. The top-up with a QR code is not allowed there.

"Important" updates in Google Play (`inAppUpdatePriority` 4 or 5) cannot be put off, like "Everybody must update" on the admin page.

Keep a private copy of `~/totoyo-keys`. Without the same key a released app can never be updated. The key and its password
must never be in the repo. The release app is another app than the debug one: both can be installed, and each has its
own coins and skins.

## Folders

| Path | Content |
| --- | --- |
| `app/src/main/cpp/core` | Math, colors and timing |
| `app/src/main/cpp/audio` | Sound mixer |
| `app/src/main/cpp/character` | Characters: bones, face, hair, clothes, their shaders, and the .glb importer |
| `app/src/main/cpp/render` | OpenGL ES drawing: light, shadows, sky, water, grass, effects, painted textures, text and panels |
| `app/src/main/cpp/scenes` | 3D models and the title and lobby worlds |
| `app/src/main/cpp/world` | Both islands, collisions, player movement, vehicles, path finding and the safe zone |
| `app/src/main/cpp/ui` | Buttons, menus and the touch controls of the match |
| `app/src/main/cpp/game` | Game flow, screens, match, bots, weapons, loot, save file, lists of skins, downloaded content |
| `app/src/main/cpp/platform` | Android window, input, sound output and main loop. `pc` holds the Linux version, `ios` the iPhone version |
| `ios` | Facts and icons of the iPhone app. `tools/build_ios_icons.py` draws the icons |
| `app/src/main/cpp/tests` | Tests that run on a computer |
| `app/src/main/kotlin` | Kotlin host and the downloader |
| `content` | Not in the repo, only in `ToToYo-server.zip`: textures, sounds, characters, skins, maps, skies and pictures |
| `tools` | Scripts that make the font file, the sounds, the painted textures, the skies and the characters |
| `scripts/make_content.sh` | Checks `content` and writes what phones download |
| `scripts/build_apk.sh` | Runs Gradle on GitHub, repeats failed downloads and shows why a build failed |
| `codemagic.yaml` | Tells Codemagic how to build the iPhone app |
| `scripts/build_ipa.sh` | Builds the iPhone app on a Mac |
| `scripts/build_signed_ipa.sh` | The same, signed with your own Apple certificate |
| `scripts/check_apk.sh` | Checks the finished APK |
| `scripts/make_keystore.sh` | Makes the signing key and gives it to GitHub |
