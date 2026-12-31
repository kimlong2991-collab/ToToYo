# Changes

## 0.41.0 (app and server)

- Server full: the server watches processor, memory and disk of the VPS. Near the limit (90%, 90%, 95%) it lets no new players and no new matches in, until there is room again. Who is playing stays.
- The loading screen says that the server is full, and the app logs in by itself when there is room.

## 0.40.3 (app)

- Wardrobe BLADE: shows only the blade again, without the hero.

## 0.40.2 (app)

- Backpacks, blades, turtle and clothes show their own colors again. The Khmer Dragon skin stays only on the AK-47.
- Wardrobe BLADE: the hero holds the chosen blade.

## 0.40.1 (app)

- Wardrobe: THROW, BLADE and RIDE show only the item, without the hero. DROP shows only the drop style effect.

## 0.40.0 (app and server)

- Dragon AR is now AK-47. The royal Khmer dragon skin fits only the AK-47.
- Scopes by the weapon list: AR up to x4, LMG up to x3. A better scope that is picked up goes straight on the gun.
- Online Top 1: phones repeat who is out, the server checks for a winner all the time and says it again.

## 0.39.0 (app and server)

**Pictures of new skins when the game starts**

- After the start, a card opens in the lobby with a new skin. It moves in 2D: it flies in, breathes, the wind goes through hair and clothes, light runs over it, and petals, stars, coins, fire or snow fall.
- X closes it and shows the next one. The button opens the skin, the box or the wheel. "Do not show again today" stops all of them until tomorrow. It comes once after a start, never after a match.
- **New page "Ads at the start" on the admin page.** Up to 5 ads. Own picture of the skin (a plain background is taken away), own background, or a skin of the game without any picture. Title, texts, button, color, five ways to come in, wind, what falls, an effect from the Effect studio, how often (every start, once a day, one time), from and until. The page shows the moving ad before it is saved.
- All of it is data. After this version, a new ad needs no new app. Pictures need Publish, everything else is on the phones at once.
- Without own ads, the game shows the newest clothes and the Khmer Dragon once a day. This can be turned off.
- The zip also has the repair of `server/src/catalog.json` from phase40.

**Changed files, app:** `game/ad_screen.cpp` (new), `game/{game,screens,save_data,account,lucky_boxes,backdrop}.*`, `scenes/thumbnails.*`, `render/ui_renderer.*`, `CMakeLists.txt`, `tests/play_tests.cpp`, `app/build.gradle.kts`. **Server:** `web/ads.js` (new), `web/{app.js,index.html,style.css}`, `src/{admin,play,state}.rs`, `test/play.mjs`, `Cargo.toml`.

## 0.38.0 (app and server)

The zip phase40 is phase39 with one repair: the item list `server/src/catalog.json` has the order that the test on GitHub wants.

**A weapon from the start**

- Who jumps from the sailing ship has a rifle in the hands: a full magazine and 120 bullets. Bots have a Dragon AR in the same way. After the landing it can be used at once, with the skin that is on it.
- The bag holds 120 more, so that these bullets take no room from other things.

**A weapon in the lobby**

- New button **WEAPON** beside the hero: choose any of the 40 weapons or the blade. The hero holds it with its skin and effects. In the wardrobe, the page WEAPON has the button SHOW IN LOBBY.
- If it is a normal rifle (AR), the match also begins with it. With everything else it begins with the Dragon AR.
- Friends of the party see the weapon in your hands. A dance puts it away.

**Changed files, app:** `game/hold_screen.cpp` (new), `game/{inventory,bots,match,save_data,account,game,screens,lobby_screen,skins_screen}.*`, `scenes/lobby_scene.*`, `CMakeLists.txt`, `tests/{battle_tests,play_tests}.cpp`, `app/build.gradle.kts`. **Server:** `src/play.rs`, `test/play.mjs`, `Cargo.toml`.

## 0.37.0 (app and server)

**New guns, boxes and slides without a new app**

This version is needed once. After it, all of these come as data with the button Publish.

- **Gun maker** on the admin page: choose the 3D model of a gun (GLB, or in a zip). The page turns it the right way, makes it light for phones in three steps, takes the magazine and the sight apart and paints where flames burn. Color of the flames, effect, dragon of light, grade, price, kind of weapon, and the lucky box it goes in.
- The game loads such guns only when somebody wants to see one, on another thread, and forgets what was not seen for a while. The Khmer Dragon works in the same way, so weak phones need less memory.
- **Lucky boxes:** own pictures of the closed and the open box, a plain background is taken away. Nine things that can fly around together: rings with locks, dragons, lightning, pillar of light, petals, stars, coins, fire, snow. An own effect from the Effect studio while the box opens. 1 to 8 seconds long.
- **Slides:** moving light from the Effect studio, and a touch can open one certain box. Up to 12 slides.
- A GLB without bones in the page Upload a zip opens in the Gun maker.
- Older apps show new guns only as a skin with dragon scales, and new boxes as the usual ones.

**Changed files, app:** `game/{content,game,lucky_boxes,lucky_screen,match,skins_screen,wheel_screen}.*`, `game/{finishes,spin_style}.h`, `scenes/{gear,hero,thumbnails}.*`, `character/gltf_character.*`, `render/effects.*`, `tests/{play_tests,battle_tests,show_export}.cpp`, `app/build.gradle.kts`.

**Changed files, server:** `web/gunmaker.js` (new), `web/{app,studio,show}.js`, `web/{index.html,style.css}`, `src/{admin,state}.rs`, `test/play.mjs`, `CONTENT.md`, `Cargo.toml`.

## 0.36.0 (app, server and game data)

**New gun: Khmer Dragon, Royal Angkor**

- Gold Khmer dragons, the temple of Angkor, blue scales, red and blue royal stones, and blue flames that move. The flames burn higher with every shot.
- Made from the picture and the 3D file of the project owner. The file had one flat, heavy form, so the gun was built again: a rounded body with real relief, a magazine that comes out for the reload, and a sight that goes away when a scope is on the gun.
- Three forms for near, middle and far (7,400, 2,320 and 720 triangles). Weak phones use smaller pictures.
- It is a skin for the Dragon AR. Other weapons get dragon scales in the same colors.
- It is seen in the hands, on the back, in the wardrobe, in the lucky boxes and in 3D on the admin page.

**Lucky boxes**

- Four new boxes: Khmer Dragon Box, Angkor Treasure, Moon Lantern and Star Crystal. Your server adds them once by itself. Boxes that you made or changed keep their price and prizes. Up to 10 boxes now.
- Two new kinds: **Angkor temple** and **Naga chest**.
- A new show for every box, about 3 seconds: energy flies in, the box beats three times, its light takes the color of the prize, then it bursts open with a pillar of light. Lightning and golden leaves for legendary and mythic prizes. Tap to skip.
- Two new ways to open: **Three rings with locks** and **Two dragons**. The admin page shows the same.

**Changed files, app:** `game/lucky_boxes.{h,cpp}` (new), `game/{lucky_screen,wheel_screen,skins_screen,game,match,content}.*`, `game/{spin_style,finishes}.h`, `scenes/{gear,hero,thumbnails}.*`, `character/gltf_character.*`, `render/{effects,scene_renderer}.*`, `CMakeLists.txt`, `tests/{play_tests,battle_tests,show_export}.cpp`, `app/build.gradle.kts`, `tools/build_dragon_gun.py` (new), `scripts/pack_show.py`.

**Changed files, server:** `src/{state,admin}.rs`, `src/catalog.json`, `web/{studio,show,app}.js`, `web/show`, `Cargo.toml`. **Game data:** `models/khmerdragon.glb` (new), `update.txt`.

## 0.35.1 (app and server)

- Fixed: "Please log in first" although you are logged in, after leaving the game and opening it again. While the app was away the connection closed and opened again without the game seeing it. Now every new connection logs in again by itself, also in the middle of a match.
- If the server still does not know the phone, the app logs in again without asking the player.
- Fixed: very rarely the game stayed without a connection after a quick leave and return.
- The server test on GitHub no longer fails by bad luck: it used skins that the test player sometimes really won in the lucky draw.

**Changed files:** `game/online.{h,cpp}`, `OnlineSocket.kt`, `tests/play_tests.cpp`, `app/build.gradle.kts`, `server/src/play.rs`, `server/test/play.mjs`.

## 0.35.0 (app and server)

**Friends in the lobby**

- Fixed: a friend who joined was only a name. Now the hero stands beside you, with the clothes, hair, blade and skins of the friend. Up to 3 friends. New clothes are seen at once.
- The name is over the head. The camera goes back a little so that all have room.
- It also works for friends who still have an older app.
- Fixed: a hard edge in the ribbon of light around the hero.

**Drop together**

- On the ship and in the air, Duo and Squad have a list **DROP TOGETHER**. FOLLOW: you jump when your friend jumps, fly beside him and land beside him.
- Move the stick, or touch STOP, to fly by yourself. If a friend follows you, the list says so. Bots of your team can lead too.

**Changed files, app:** `game/match_follow.cpp` (new), `game/{lobby_screen,game,online,match,match_net,map_target,net_play,bots}.*`, `scenes/lobby_scene.*`, `ui/match_controls.h`, `render/effects.cpp`, `CMakeLists.txt`, `tests/play_tests.cpp`, `app/build.gradle.kts`.

**Changed files, server:** `src/{play,room}.rs`, `test/play.mjs`, `Cargo.toml`.

## 0.34.0 (app)

- The iPhone app is built only on codemagic.io. GitHub builds only the Android app, the workflow `ios.yml` is gone.
- `bash push-totoyo.sh ios` pushes the code, starts the build on Codemagic and saves the IPA in Downloads, or the log if it fails. New: `ios signed`.
- The game itself is the same as 0.33. The server needs no update.

**Changed files:** `codemagic.yaml`, `scripts/build_signed_ipa.sh` (new), `scripts/build_ipa.sh`, `.github/workflows/ios.yml` (deleted), `app/build.gradle.kts`, `README.md`. **Script:** `push-totoyo.sh`.

## 0.33.0 (app and server)

**iPhone and iPad**

- The same game as an iPhone app: iOS 15 or newer, landscape, up to 120 pictures per second, sound, voice chat, online, downloads that go on where they stopped.
- `bash push-totoyo.sh ios` pushes the code, builds the app on GitHub and saves `ToToYo-ios.ipa` in Downloads. If it fails, it saves the log.
- Optional: signed with your own Apple certificate from GitHub secrets.
- iPhones and Android phones play together.
- Not there: the update screen for the app itself. Apple does not allow it.

**Server**

- Knows iPhones. New switch in **Anti-cheat**: "iPhones may always come in". It matters only when unknown apps are kept out.

The Android app plays the same as 0.32. Old apps can go on.

The server tests on GitHub (`server/test/{play,login}.mjs`) no longer depend on a fast computer.

**Changed files, app:** `platform/content_store.{h,cpp}`, `platform/ios/` (all new), `core/sha256.h`, `CMakeLists.txt`, `tests/core_tests.cpp`, `app/build.gradle.kts`, `ios/`, `scripts/build_ipa.sh`, `tools/build_ios_icons.py`, `.github/workflows/ios.yml` (new), `.gitignore`, `README.md`.

**Changed files, server:** `src/{guard,admin}.rs`, `web/studio.js`, `test/play.mjs`, `Cargo.toml`, `README.md`. **Script:** `push-totoyo.sh`.

## 0.32.0 (app and server)

**Team play**

- Duo and squad: without health you are knocked down, not out. You can look around, but do nothing else. Red HP counts down from 100 to 0 in 45 seconds.
- A friend comes close and touches HELP. After 5 seconds you stand again with 60 HP. Bots of your team help too, and enemies do the same for their team.
- If nobody helps, or the last friend falls too, you are out. The kill counts for the one who knocked you down.
- Friends still fight: you watch them. If your team wins, you win too.
- The result shows everybody of the team: kills, points and rank, with a button to add them as friends. A team gets its points together.

**Friends**

- Three pages: Friends, Last match, Blocked. Buttons: INVITE, DELETE, BLOCK.
- Last match: everybody who played with you, your team first. Only the last match is kept.
- Blocked players cannot send requests, write or speak to you.

**Settings**

- "Bot players" is gone. Your rank decides how good the bots are.

Apps with 0.28 to 0.31 can still play with the new one, but only the new app has the help and the new pages.

**Changed files, app:** `game/match_help.cpp` (new), `game/{match,match_net,match_watch,bots,net_play,inventory,talk_screen,game,account,online,online_screens,screens,rank_screen}.cpp`, `game/{match,bots,net_play,inventory,game,online,rank}.h`, `scenes/hero_motion.{h,cpp}`, `ui/match_controls.h`, `CMakeLists.txt`, `tests/play_tests.cpp`, `app/build.gradle.kts`.

**Changed files, server:** `src/{room,play,state,main}.rs`, `test/play.mjs`, `Cargo.toml`, `README.md`. **Content:** `update.txt`.

## 0.31.0 (app and server)

**Anti-cheat**

- The server gives points for strange things: jumps, speed, flying, damage, range, rate of fire, almost only headshots, not dying, skins that are not owned, a fast clock, a changed app, cheat tools.
- 10 points in one match throw a player out. A ban for some days after 40 points can be switched on. Points fade away.
- New page **Anti-cheat**: players with points, what happened and when, ban for days, "It was no cheat".
- The app looks for debuggers and known cheat tools, and answers a question of the server with its signing key. Changed apps can be kept out.
- Skins that a player does not own are taken away by the server and not shown to anybody.

**Own effects as code**

- New page **Effect studio**: write GLSL code for skins, clothes, weapons, the wheel and the boxes. Live 3D view, line of the mistake, work for the phone, sliders, "Copy for an AI".
- Ten examples: phoenix, star river, thunder, liquid gold, sakura wind, neon rain, portal, mandala, firework, holy light. Six new skins use them.
- Lucky wheel: 4 shapes, 6 movements, own colors, seconds, effects behind it, on it and for a win.
- Lucky boxes: chest, lantern, lotus, dragon egg, crystal; 4 ways to open; effects.
- Apps before 0.31 do not show the new skins and styles, everything else goes on working. Old and new apps play together.

**Changed files, app:** `render/live_effects.{h,cpp}` (new), `render/effects.{h,cpp}`, `render/scene_renderer.{h,cpp}`, `scenes/hero.cpp`, `core/sha256.h` (new), `platform/guard.{h,cpp}` (new), `platform/android_host.{h,cpp}`, `game/spin_style.h` (new), `game/{finishes.h,content.cpp,wheel_screen.cpp,lucky_screen.cpp,game.h,game.cpp,host.h,online.h,online.cpp,account.cpp}`, `CMakeLists.txt`, `tests/play_tests.cpp`, `MainActivity.kt`, `app/build.gradle.kts`.

**Changed files, server:** `src/{effect,guard}.rs` (new), `src/{main,admin,play,room,state}.rs`, `web/{effects,studio}.js` (new), `web/{app.js,show.js,index.html,style.css}`, `web/show/`, `test/effects.mjs` (new), `test/play.mjs`, `Cargo.toml`, `README.md`, `CONTENT.md`. **Content:** `effects/` (new), `catalog.txt`, `update.txt`. **GitHub:** `android.yml`.

## 0.30.2 (server only)

- The admin page has no name and password any more. Log in with Telegram: only the account of the owner can come in. The page does not show who that is.
- "Remember me for 30 days". A restart of the server does not log out any more.
- Logins & log: all browsers that are logged in, with a button to log them out.
- The command `totoyo` on the VPS shows a menu: status, login link, Telegram bot, restart, stop, start, live log, backups.
- The installation and the admin page do not ask to connect Cloudflare any more. If it is connected already, it goes on working.

**Changed files:** `server/src/login.rs` (new), `server/src/{admin,main,state}.rs`, `server/web/{app.js,style.css}`, `server/install.sh`, `server/test/login.mjs` (new), `server/test/play.mjs`, `.github/workflows/android.yml`, `vps-totoyo.sh`.

## 0.30.1 (app and server)

- The game has one address only: `totoyo.kz.ci`. The address made of the IP is gone from the app, the server and the scripts.
- The installation checks the domain first. If it does not lead to the VPS, nothing is changed.
- `bash vps-totoyo.sh` needs no IP any more.
- Apps with 0.28 or older know only the address with the IP. They cannot connect after the update of the server and need the new APK. 0.29 and 0.30 go on working.

**Changed files:** `MainActivity.kt`, `assets/server-spare.txt` (deleted), `scripts/check_apk.sh`, `server/install.sh`, `server/web/app.js`, `push-totoyo.sh`, `vps-totoyo.sh`.

## 0.30.0 (app and server)

**New versions of the app inside the game**

- New update screen: a ring of light and a bar from 0 to 100 %, the size like "12.4 MB / 100 MB", the speed, the time that is left, the old and the new version, and what is new. Light runs through the bar, sparks fly into the ring, and rings of light spread when it is done.
- It has a look for every step: found, downloading, paused, checking, ready, permission, installing, stopped.
- The app from GitHub gets new versions from the own server. The download goes on after a pause, after the app was closed and after a lost connection. The size, the checksum, the name of the app and the signing key are checked before it is installed.
- The app from Google Play gets new versions from the store, with the same screen.
- During a match the download waits, so that the ping stays low. It goes on after the match.
- "Everybody must update": the old version cannot play any more until it is updated.
- The bars of the first download and of the game data have the new look too.

**Admin page: App update**

- Choose the zip from GitHub Actions or the APK. The page reads the version, shows the upload from 0 to 100 %, and sends the version to all phones.
- It warns when the APK has another signing key or is older, because phones would refuse it.
- One link for new players that always gives the newest version: `https://totoyo.kz.ci/app/ToToYo.apk`.

**GitHub**

- Two kinds of the app: `direct` (APK) and `play` (AAB for Google Play). With the signing key in the secrets each run also makes `ToToYo-play-aab`.
- Players with 0.28, 0.29 and 0.30 can play together.

**Changed files:** `game/update_screen.cpp` (new), `game/{game,host,shine}.h`, `game/{game,screens,lobby_screen,account}.cpp`, `platform/android_host.*`, `AppUpdater.kt` (new), `app/src/direct/` (new), `app/src/play/` (new), `MainActivity.kt`, `app/build.gradle.kts`, `gradle/libs.versions.toml`, `.github/workflows/android.yml`, `server/src/app.rs` (new), `server/src/{main,admin,play,state}.rs`, `server/web/{app.js,style.css}`, tests.

## 0.29.0 (app and server)

**Real effects of the heroes in place of drawn ones**

- Fall from the ship: the air in front of the hero burns. Flames in the color of the drop style stream back, with thin smoke and glowing grains that are torn off. No more paper stars.
- Flying sword: a jet of flame behind the handle, with fast sparks.
- Landing: a wave of light and dust over the ground.
- Knockout: the body burns up in flames of light, dust is pushed away, sparks fly up.
- Healing: warm green light that rises, in place of plus signs.
- Around the hero: low glowing mist at the feet, small tongues of energy behind the body, embers that flicker and move in curls.
- Magic circle, ribbons, pillars of light and the dragon: they burn unevenly, with veins, threads and drifting dust, and do not look like plastic any more. The dragon dance has flames that blow off its body.
- Fire staff: real tongues of fire. Airdrop: a meteor with fire and smoke, then red signal smoke in the wind.
- Phones with low graphics draw fewer flames, and far heroes only a few.

**Address totoyo.kz.ci**

- The app uses `totoyo.kz.ci`. If it does not answer, the app takes the old address of the same server by itself (`assets/server-spare.txt`).
- The server answers under both names, so older apps go on working. An update of the server keeps the domain.
- `install.sh` says it when the domain does not point to the VPS yet, and goes on with the old address.
- Players with 0.28 and 0.29 can play together.

**Changed files:** `render/effects.*`, `render/scene_renderer.*`, `scenes/hero.cpp`, `scenes/magic.cpp`, `scenes/dances.cpp`, `game/match.*`, `MainActivity.kt`, `OnlineSocket.kt`, `ContentDownloader.kt`, `assets/server.txt`, `assets/server-spare.txt` (new), `server/install.sh`, `push-totoyo.sh`, `vps-totoyo.sh`.

## 0.28.0 (app and server)

**Game**

- Target on the map: touch the large map to set it, touch it again to take it away. It is seen on the large map with a line to it, on the small map, on the compass, and in the world as a line of light with the distance. The own team sees it too, everybody in another color. It goes away when you are there.
- Random place: on the ship or in the air, open the map and touch RANDOM PLACE. The hero jumps at the right moment and flies to a house by itself. FLY THERE does the same with a target that you chose. The stick takes over at any time.
- Random map: after the last map, CHANGE MAP has "Random map". It is another one every 4 minutes, and the same for all players, so they still meet.
- The zone is somewhere else in every match, also half over the sea, and the ship takes more different ways.
- New colors of the zone: violet while it waits, orange while it closes, red at the end. The next safe zone is green. What is outside is colored on both maps. The wall is a curtain of light with bright lines.
- Players with 0.27 and 0.28 do not meet in a match.

**Admin page**

- Look in 3D: all clothes, skins, backpacks, blades, hair and ornaments with the same models, pictures, light and effects as in the game. Turn them with a finger, make them larger with two. Also in the skin maker (on guns, man, woman, backpack, blade, turtle), in Skins & items while you change colors, under Shop prices, and for 3D models and pictures of a zip before you add them.
- CPU, RAM, disk: live values of the VPS every 2 seconds, lines of the last 24 hours, bandwidth now, today, of the month and of each day, memory of the game server, size of its files.

**New files:** `game/map_target.cpp`, `tests/show_export.cpp`, `scripts/pack_show.py`, `server/build.rs`, `server/src/watch.rs`, `server/web/show.js`, `server/web/show/` (only in ToToYo-server.zip). **Changed files:** `game/match.*`, `game/match_net.cpp`, `game/net_play.*`, `game/screens.cpp`, `game/game.*`, `game/lobby_screen.cpp`, `game/play_online.cpp`, `world/safe_zone.cpp`, `world/player.*`, `CMakeLists.txt`, `tests/*`, `server/src/admin.rs`, `server/src/main.rs`, `server/src/room.rs`, `server/web/app.js`, `server/web/style.css`, `server/web/index.html`.

## Server 0.27.1

- Skins, maps, pictures and sounds can come from Cloudflare (free plan, no domain, no bank card). Accounts and matches stay on the VPS. The app stays 0.27.0.
- New files go there by themselves after Publish. If a phone can not get a file there, it gets it from the VPS.
- The admin page shows under "Files & update" how many files are on Cloudflare.

**New files:** `server/cloudflare.py`, `server/test/cloudflare_test.py`. **Changed files:** `server/install.sh`, `server/src/main.rs`, `server/src/content.rs`, `server/src/admin.rs`, `server/src/web.rs`, `server/web/app.js`, `server/README.md`.

## 0.27.0

- Scopes are things to find now, from x1 to x8. Only scopes that you picked up can be used. Without one, aiming is over the shoulder.
- A scope that you pick up goes on your gun when it fits and is better. The others wait in the backpack. While aiming, one touch changes between the scopes that you have.
- Each of the two large guns has its own scope. The weapon card shows it, like x4. When you change a gun, its scope stays with you.
- Backpack: every scope has its own place, with "PUT ON", "TAKE OFF" and drop.
- Colors in the backpack and in the pick list: green is for the gun in your hands, blue for the other gun, red with a pale picture and a "no" sign is for none of your guns. That is so for scopes and for ammo.
- The smart picker leaves scopes that fit none of your guns.
- A little more scopes and a little less ammo lie on the ground. Players with 0.26 and 0.27 do not meet in a match. The server does not need an update.

**Changed files:** `game/inventory.*`, `game/battle.*`, `game/bots.cpp`, `game/match.*`, `game/match_scope.cpp`, `game/backpack_screen.cpp`, `game/game.h`, `game/play_online.cpp`, `scenes/hero.*`, `scenes/thumbnails.cpp`, `tests/battle_tests.cpp`, `tests/play_tests.cpp`.

## 0.26.1

- Aiming is now seen with the eyes of the hero: the camera goes behind the gun, and the gun with its skin is in front of you.
- x1 is an open sight on the gun with a red ring and dot. Nothing covers the view.
- x2 to x8: a large glass with a dark rubber ring, knobs on top and on both sides, and a foot on the gun. The scope comes up when you aim, moves a little when you turn and jumps when you shoot. The world around it is out of focus.
- x4 is now really four times as large as the view without aiming, and so are all others.
- The blurred world is drawn with far fewer points, so a scope is less work for the phone.
- Players with 0.26.0 and 0.26.1 can play together. The server does not need an update.

**Changed files:** `game/match_scope.cpp`, `game/match.*`, `game/game.*`, `render/scene_target.*`, `scenes/gear.*`, `tests/play_tests.cpp`.

## 0.26.0

- Smoother under many flower trees and tulips. Leaves are drawn in two steps, so a phone paints every point of a leaf only once instead of many times one over the other. Flowers that are far away or behind the player are not drawn, and far trees change to the simple form earlier. At the avenue of flower trees 7 to 14% fewer triangles are drawn with the same look; how much faster it is depends on the phone.
- With graphics set by hand, the sharpness now also adapts when a phone gets too slow. Phones with a very large screen use a lighter edge smoothing in matches.
- New scopes x1, x2, x3, x4, x5, x6, x7 and x8, each with its own shape and cross. The scope is a round glass on the gun, not the full screen: only the glass is enlarged. SMG up to x3, rifles up to x6, sniper rifles up to x8. Buttons beside the glass change the scope. Airdrops have x6 to x8.
- New page "Sensitivity and camera" in the settings: turning speed for looking, aiming and every group of scopes, distance of the camera, wide view.
- Pictures in shop, wardrobe and lucky draw are sharp: clothes and hair are drawn much finer, large cards are drawn in the exact size of the screen, one in each picture so that nothing stops.
- New: lucky wheel with a free turn every day, and lucky boxes. The server decides, and all chances are on the screen. They need a login.
- Slides of the lobby come from the server, with pictures, and open what the admin chose.
- New skins with a picture of your own.
- New admin page, made for phones: small, with signs, a bar at the bottom, and one button to publish. New pages: slides, loading picture, wheel, boxes, skin maker, upload of a zip that sorts everything by itself. All old pages are still there.
- Players with 0.25 and 0.26 do not meet in a match, because the scopes on the ground are different. The server must be updated first.

**New files:** `game/match_scope.cpp`, `game/sense_screen.cpp`, `game/wheel_screen.cpp`.

**Changed files:** `render/scene_renderer.*`, `render/scene_target.*`, `render/ui_renderer.*`, `world/world_view.cpp`, `core/quality_governor.h`, `character/gltf_character.cpp`, `scenes/gear.*`, `scenes/thumbnails.*`, `ui/match_controls.h`, `game/account.cpp`, `game/airdrops.cpp`, `game/backpack_screen.cpp`, `game/battle.cpp`, `game/content.cpp`, `game/finishes.h`, `game/game.*`, `game/inventory.*`, `game/lucky.*`, `game/lucky_screen.cpp`, `game/match.*`, `game/play_online.cpp`, `game/save_data.*`, `game/screens.cpp`, `game/shop_screen.cpp`, `game/skins_screen.cpp`, `game/talk_screen.cpp`, `game/weapons.h`, `CMakeLists.txt`, `tests/*`; server: `src/admin.rs`, `src/content.rs`, `src/play.rs`, `src/state.rs`, `web/*`, `test/play.mjs`; data: `update.txt`.

## 0.25.0

- New: the heroes dance. Eight styles with their own steps, music and light: Apsara, Ramvong, Wave, Groove, Robot, Whirl, Dragon and Star Party. The button with the dancer opens the picker, where a small figure shows every dance. The camera walks around to the face, and the first step ends the dance.
- Everybody sees the same step at the same time. Bots dance on the waiting island, and bots of the own team join in.
- In the lobby the button DANCE shows one style after the other.
- New: messages in a match, to all or only to the own team. With eight ready messages for one touch, the own keyboard of the game, and a list of the last messages.
- New: voice in a match, to all near the player (160 meters, louder when close) or only to the own team. Microphone and voices have a button each: ALL, TEAM or OFF. Speakers have a sign with their name, and the game gets a little quieter while somebody speaks.
- The microphone is off at the start of every match. The phone asks for permission only when it is turned on. Voices and messages are not kept anywhere, neither on the phone nor on the server.
- MUTE for every player who talks. Who is out talks only with the own team.
- The server passes on dances, messages and voices, and stops a flood of them. It must be updated for the new things to work. Players with 0.24 and 0.25 can play together, but 0.24 does not show dances, messages and voices.
- Messages and voices need real players and a login. In a match with bots only, the game says so.

**New files:** `scenes/dances.*`, `audio/voice.*`, `game/talk.*`, `game/talk_screen.cpp`, `platform/audio_input.*`.

**Changed files:** `scenes/hero.*`, `scenes/hero_motion.*`, `scenes/lobby_scene.*`, `audio/mixer.*`, `audio/sounds.h`, `game/match.*`, `game/match_net.cpp`, `game/net_play.*`, `game/bots.*`, `game/game.*`, `game/host.h`, `game/screens.cpp`, `game/lobby_screen.cpp`, `game/online_screens.cpp`, `game/save_data.*`, `game/account.cpp`, `ui/control_layout.*`, `ui/match_controls.h`, `render/font.h`, `platform/android_host.*`, `platform/android_main.cpp`, `CMakeLists.txt`, `AndroidManifest.xml`, `MainActivity.kt`, `assets/ui.font`, `tests/core_tests.cpp`, `tests/play_tests.cpp`, `tools/build_font.py`, `tools/build_sounds.py`, `server/src/room.rs`, `server/test/play.mjs`; data: `sounds.bin`, `update.txt`.

## 0.24.1

- Smoother between many trees and houses. The shadows of trees and houses are kept and only drawn again, a quarter in each picture, when the player has moved. Before, they were drawn in every picture and were the most expensive part of a forest.
- Every group of trees changes to its simple form by its own distance, not a whole piece of the map at once. Far pines look better than before.
- The own hero uses lighter forms in a match. The home screen keeps the finest one.
- Even pictures: with automatic graphics, a phone with a fast screen that cannot hold 90, 120 or 144 gets half the speed (at least 60) without ups and downs, and tries the full speed again later. The picture stays sharper, because detail goes down before sharpness.
- The search of a way for bots is spread over several pictures. The simple graphics are prepared while loading. Both stopped the picture for a moment before.
- Boughs right in front of the camera become thin, so the hero is seen in a thick forest.
- No smoke clouds below the sailing ship any more.
- The server and the game data are the same as for 0.24.0, and both versions can play together.

**Changed files:** `render/scene_renderer.*`, `render/mesh.*`, `world/world_view.*`, `world/navigation.*`, `game/bots.*`, `game/match.cpp`, `game/game.*`, `core/quality_governor.h`, `scenes/hero.*`, `scenes/magic.*`, `character/gltf_character.cpp`, `tests/core_tests.cpp`.

## 0.24.0

- New: a giant turtle to ride instead of car and motorcycle. Six legs walk and run with the real way on the ground, the long neck looks into the curve, it breathes, lamps and plants swing. Heavy steps, dust under the feet, white water. It climbs over low things and swims through rivers. The hero sits on a saddle and holds the reins. All ride skins fit on it.
- New: the sailing ship is the one from the file of the project owner, with sails that fill and flags that beat. Smoke clouds lie over the map below it.
- New: all men have the new 3D head with long hair that moves. The hair colors of the wardrobe work on it.
- Item list: rounds for the gun in the hands are green, for the other guns blue.
- New setting "Smart auto pick" (off at first): useful things come into the bag by themselves: rounds for the own guns, a first gun, a better bag or scope, some things to heal. What the player put down stays there.
- New setting "Aim": Normal is without help. Help 10% and Help 20% turn the view that small part of the way to an enemy near the middle, never all the way and never through walls.
- Much more on the ground: also outside of houses, along roads and in the wild, and often two things together.
- The bag has a bar from 0 to 100% on its button and in the backpack screen. It turns gold, then red and beats when the bag is full.
- Faster with many players: the Fire Mage had only one very heavy form, now it has three. Only the nearest fighters are fine, a crowd has fewer shadows, the own shadow uses a simple form. In a test with 31 fighters around the hero there are 60% fewer triangles to draw.
- Real players meet only players with the same version.

**New files:** `tools/glb_kit.py`, `tools/rig_turtle.py`, `tools/make_ship.py`, `tools/rig_head.py`, `tools/add_lods.py`; data: `characters/male_head.glb`, `models/turtle.glb`, `models/ship.glb`.

**Changed files:** `world/vehicle.*`, `world/world_map.*`, `scenes/vehicles.*`, `scenes/magic.*`, `scenes/hero.*`, `scenes/hero_motion.*`, `scenes/lobby_scene.*`, `scenes/thumbnails.cpp`, `character/gltf_character.*`, `character/character_renderer.h`, `character/character_parts.h`, `character/character_face.cpp`,
`game/match.*`, `game/match_net.cpp`, `game/battle.*`, `game/bots.cpp`, `game/game.*`, `game/screens.cpp`, `game/skins.h`, `game/skins_screen.cpp`, `game/online_screens.cpp`, `game/backpack_screen.cpp`, `game/save_data.*`, `game/account.cpp`, `game/play_online.cpp`, `render/font.h`, `ui/control_layout.cpp`, `audio/sounds.h`,
`assets/needed.txt`, `assets/ui.font`, the tests, `tools/build_font.py`, `tools/build_sounds.py`, `server/src/content.rs`, `server/CONTENT.md`; data: `characters/mage.glb`, `sounds.bin`.

## 0.23.0

- New: a sailing ship with a dragon head flies everybody to the island instead of the airplane. Its sails fill with wind, flags beat, feathers of light row through the air, and it swims on a bed of clouds. It also flies over the lake of the home screen and waits above the starting island.
- New: no parachute any more. A sword of light comes and the hero stands on it down to the ground. It is faster and flies farther than the parachute did.
- New: who is knocked out leaves by magic: a circle opens, the body rises, turns and flies up in a pillar of light. A box stays there with everything he carried. A thin light shows it, and it is gone when it is empty. Real players see the same.
- New: the home screen stands in a rendered picture: wet stone, lotus lake, forest, mountains and the temple, for each of the four skies. The floor stays under the feet when the camera moves, the lake moves, the hero has his shadow and reflection. It costs a phone less than the old 3D garden.
- New design of the home screen: painted signs on the buttons, thinner glass, parts that fly in, lights, and a START button with rings of light.
- Players online instead of "31 bots": the real number from the server, short like 950, 1.2K, 100K, 1M.
- Ping, bars and FPS are in one line at the bottom, on the title, at home and in a match.
- The loading picture shows the sailing ship and swords instead of the plane and parachutes.
- Sounds: ship with wind, wood and bells; flying sword; teleport; box.
- Real players meet only players with the same version.

**New files:** `scenes/magic.*`, `tools/lobby_picture.cpp`, `tools/finish_lobby.py`; data: `lobby/*.png`, `pictures/home.png`.

**Changed files:** `scenes/lobby_scene.*`, `scenes/hero_motion.cpp`, `scenes/props.*`, `render/effects.*`, `render/scene_renderer.*`, `render/ui_renderer.*`, `world/player.*`, `world/world_map.cpp`, `game/match.*`, `game/match_watch.cpp`, `game/battle.*`, `game/bots.cpp`,
`game/game.*`, `game/lobby_screen.cpp`, `game/online_screens.cpp`, `game/screens.cpp`, `game/skins_screen.cpp`, `game/play_online.cpp`, `core/number_text.h`, `audio/sounds.h`, `ui/control_layout.cpp`, `assets/needed.txt`, `assets/pictures/loading.png`, `CMakeLists.txt`, `tests/core_tests.cpp`,
`tools/build_icons.py`, `tools/build_sounds.py`, `server/src/content.rs`, `server/CONTENT.md`; data: `sounds.bin`, `pictures/loading.png`.

## 0.22.0

- New: the Mekong River cuts every map right down the middle, with beaches, lotus and its own sound. Three bridges for each map. Roads and some places moved for it.
- New: long Mekong boats at both banks. They have an engine with a long shaft, slide in curves, make white water, and other players see them.
- New: doors in houses, mansions, Khmer houses and the haunted house. A button opens and closes them, shots, blows and explosions break them. Closed doors stop bullets and looks. Bots open them. With real players everybody sees the same doors.
- Lobby: the row of INVITE buttons above the hero is gone. His name stands over his head, one INVITE button in front of him, friends beside him.
- Fixed: at the haunted house one could walk into its towers and walls and see only black. Everything of the model up to 14 meters is solid now, and its shade is brighter.
- Real players meet only players with the same version.

**New files:** `scenes/doors.*`, `tools/solid_haunted_house.py`.

**Changed files:** `world/world_map.*`, `world/map_plan.*`, `world/vehicle.*`, `world/navigation.cpp`, `world/world_view.cpp`, `scenes/vehicles.*`, `scenes/hero_motion.cpp`, `game/match.*`, `game/match_net.cpp`, `game/net_play.*`,
`game/battle.*`, `game/bots.*`, `game/game.cpp`, `game/lobby_screen.cpp`, `game/play_online.cpp`, `ui/match_controls.h`, `ui/control_layout.*`, `audio/*`, `character/gltf_character.*`, `render/font.h`, `assets/ui.font`, `assets/maps/forest.txt`, `CMakeLists.txt`, the tests,
`tools/build_font.py`, `tools/build_sounds.py`, `tools/make_haunted_house.py`, `server/src/room.rs`, `server/web/app.js`, `server/CONTENT.md`; data: `sounds.bin`, `models/haunted.glb`, `maps/*`.

## 0.21.0

- Game data only on the own server: the app has the address of the server inside (`assets/server.txt`) and gets everything from there. The project on GitHub has no textures, sounds, characters, skins or pictures any more, and `ToToYo-data` is not used.
- Houses are much bigger: about 1.5 times as wide, with higher rooms and larger windows. Khmer houses, mansions, warehouse and the haunted house grew too. New fresh colors: yellow, cream, sky, mint, coral, lilac, white.
- Glass breaks: from bullets, blades, grenades and jumps. Pieces fly, fall and lie on the floor, and sharp rests stay in the frame.
- Faster: run 6.7 m/s (was 5.6), sprint 10.2 (was 8.4), crouch, crawl and swim too. The jump is higher and quicker, leaning takes half the time.
- Run lock: push the stick far up and let go on the lock. A touch on the stick ends it.
- Grenades: the button takes one into the hand, FIRE throws it. Holding FIRE longer throws it farther, a ring and the meters show how far.
- New explosion: flash, fire that rolls up and cools to smoke, dust along the ground, stones, glowing pieces, a burnt place, and the camera shakes.
- Sound: all guns, the explosion, steps and hits are new, with an echo of the island. Far shots are dull and roll over the hills. New: bullets that fly past the head, being hit, glass, falling stones, steps of others nearby, birds and insects.
- New home music in the style of a Khmer pinpeat orchestra: roneat, kong vong, sralai, khloy, chhing, sampho and skor thom. Original, calculated.
- Fixed: a fast jump up a steep hill could go into the ground.
- Real players meet only players with the same version.

**Moved:** `content` is only in `ToToYo-server.zip`. `content/HOWTO.md` is `server/CONTENT.md`.

**New files:** `assets/server.txt`, `server/CONTENT.md`.

**Changed files:** `world/world_map.*`, `world/world_view.*`, `world/navigation.cpp`, `world/player.*`, `scenes/hero_motion.cpp`, `render/effects.*`, `render/scene_renderer.*`, `ui/match_controls.*`, `audio/*`,
`game/battle.*`, `game/match.*`, `game/match_net.cpp`, `game/net_play.*`, `game/play_online.cpp`, `game/game.cpp`, `ContentDownloader.kt`, `MainActivity.kt`, `app/build.gradle.kts`, `gradle.properties`, the tests,
`scripts/check_apk.sh`, `.github/workflows/android.yml`, `tools/build_sounds.py`, `server/src/room.rs`, `server/src/content.rs`.

## 0.20.0

- Faster in houses: walls hide what is behind them, and hidden things are not drawn. Trees, houses, grass, flowers, loot and players behind walls cost nothing now. Map pieces are cut into small fields, near things are drawn first, and shadows draw only what is near. In rooms about half of the triangles are left.
- Automatic graphics answer at once when a place is heavy.
- Fixed: pressing fire during a reload shoots with the bullets that are still in the gun.
- New: a card shows who knocked the player out: name, weapon, distance, health that was left.
- New: WATCH. The camera follows the one who did it, then others. Arrows change the player, a finger looks around. With real players: only the own team as long as it is still fighting.
- New: team places in the lobby, `DUO 1/2`, `SQUAD 2/4`, with INVITE. In a match the team and its health are beside the small map.
- The APK is small: textures, sounds, characters, maps and pictures are downloaded at the first start, from the game server or from GitHub. It goes on by itself on Wi-Fi, asks on mobile data, and continues after a break.
- The server publishes the data of a new version by itself. Files that the game needs cannot be deleted in the admin page. Backups of players are small again.

**New files:** `render/occlusion.*`, `game/match_watch.cpp`, `assets/needed.txt`.

**Moved from `app/src/main/assets` to `content`:** `textures.bin`, `sounds.bin`, `characters/*.glb`, `models/haunted.glb`, `pictures/ranks.png`, `pictures/icons.png`, `maps/*.png`. `assets/pictures/loading.png` is smaller, the large one is in `content`.

**Changed files:** `render/mesh.*`, `render/scene_renderer.*`, `world/world_view.*`, `core/quality_governor.h`, `game/battle.cpp`, `game/inventory.h`, `game/match.*`, `game/match_net.cpp`,
`game/bots.*`, `game/game.*`, `game/screens.cpp`, `game/lobby_screen.cpp`, `game/content.*`, `ui/match_controls.h`, `platform/pc`, `ContentDownloader.kt`, `MainActivity.kt`, the tests, `CMakeLists.txt`,
`scripts/check_apk.sh`, `.github/workflows/android.yml`, the tools (new paths), `server/src/{content,main,admin}.rs`, `server/install.sh`.

## 0.19.0

- Every kind of gun has its own crosshair. The shotgun has large brackets as wide as its shot: `( . )`. It opens with every shot. Red: an enemy where the gun is strong. Orange: an enemy, but too far for this gun.
- Damage depends on the distance. Shotgun: one hit from very close (up to 7 m), weak behind 22 m. SMG: fastest shots, best below 25 m. AR: more damage, full up to 110 m. Sniper rifles and DMRs: full everywhere.
- Faster and different recoil for each kind, a pump after shotgun and sniper shots, and the view comes back after shooting.
- New effects: bullets of chrome with a line of light, white air behind sniper bullets, a wide flash and a ring of air for strong guns, chrome rings around bullet holes that glow at first.
- Large orange numbers for hits of 100 and more.
- The armory shows how far a gun has its full damage.
- Real players meet only players with the same version. The server needs this version, or it refuses strong hits.

**Changed files:** `game/weapons.h`, `game/battle.*`, `game/match.*`, `game/bots.cpp`, `game/armory.cpp`, `game/play_online.cpp`, `scenes/hero.*`,
`scenes/hero_motion.*`, `tests/battle_tests.cpp`, `tests/catalog_export.cpp`, `server/src/guns.json`.

## 0.18.0

- No button to begin a match any more. All wait on the island for 25 seconds: a clock, the number of players, and a large count for the last five seconds with sound.
- Ping (ms) and FPS are at the bottom of the screen during a match. The setting "Ping and FPS" hides them.
- New painted icons: coin, diamond, knockout, headshot. A large sign shows every knockout of the player.
- Pets are gone from the game, the shop, the draws and the admin page. What accounts own stays saved.

**New files:** `tools/build_icons.py`, `assets/pictures/icons.png`. **Removed:** `scenes/pets.*`.

**Changed files:** `render/ui_renderer.*`, `game/match.*`, `game/match_net.cpp`, `game/shine.h`, `game/lobby_screen.cpp`, `game/skins_screen.cpp`,
`game/shop_screen.cpp`, `game/lucky*.cpp`, `game/rank_screen.cpp`, `game/online_screens.cpp`, `game/screens.cpp`, `game/play_online.cpp`, `game/account.cpp`,
`game/save_data.*`, `game/game.*`, `game/catalog.h`, `scenes/lobby_scene.*`, `scenes/thumbnails.*`, `ui/match_controls.h`, `CMakeLists.txt`, the tests,
`server/src/{play,admin}.rs`, `server/web/app.js`.

## 0.17.0

- New: matches with real players and bots together, by rank. Needs the new server. Without it everybody plays with bots as before.
- New: ping (ms) beside the small map during a match, and a message when the connection is lost.
- New: three guns: two large ones and a pistol.
- New map in the app: Haunted Forest, 1.6 times as wide as the old island. Haunted house with rooms on four floors, three mansions with three floors, larger houses and trees.
- New parachute: a wing with thirteen cells, ribs, lines and slider. It opens, swings, leans into curves and falls down after the landing. Five colors.
- New: "Players you may know" on the friends page.
- New: red dots on new things: shop, draws, events, clothes, skins, maps.
- Fixed: large numbers of coins and diamonds have room everywhere (123.4K, 1.23M).
- Maps can have `size`, `house_size` and `tree_size`, and the places `mansion` and `haunted`.

**New files:** `game/net_play.*`, `game/match_net.cpp`, `game/play_online.cpp`, `core/number_text.h`, `assets/maps/forest.*`,
`assets/models/haunted.glb`, `tools/make_haunted_house.py`, `server/src/room.rs`, `server/src/guns.json`.

**Changed files:** `world/*` (size of the island, new houses), `game/match.*`, `battle.*`, `bots.*`, `inventory.*`, `airdrops.*`, `weapons.h`,
`backpack_screen.cpp`, `lobby_screen.cpp`, `skins_screen.cpp`, `shop_screen.cpp`, `lucky_screen.cpp`, `online*`, `account.cpp`, `content.*`,
`game.*`, `screens.cpp`, `scenes/props.cpp`, `ui/match_controls.h`, `OnlineSocket.kt`, `server/src/{main,play,state,web}.rs`, the tests.

## 0.16.0

**Online**

- New: a game server in Rust (folder `server`) with WebSocket, and an admin page. It needs no other packages of Rust.
- New: accounts. The game tells at once if a name is already used. Every player gets an ID with 8 digits.
- New: friends (300 at most), requests, online / in a match / offline, invitations and parties of four.
- New: ping and number of players online on the home screen.
- New: events with a date (sale, gift, rank points, coins, extra diamonds), and a page for them.
- New: a touch on the diamonds shows the diamond packs from cheap to large. The admin confirms every payment by hand.
- With an account, the server decides about coins, diamonds, prizes, draws and rank points.
- The admin can change prices, lucky draws, events, seasons, skins and maps, and publish updates for the app.
- Not yet: other real players inside a match. All others in a match are bots.

**Home screen and graphics**

- New home screen: profile card, squares with light, one WARDROBE button for clothes, weapons, backpacks and pets.
- The hero on the home screen is drawn in full size with fine lines, relief and light from behind.
- New leaves, blossoms, needles and bark. New trees, tulips and lotus with veined leaves, buds and seed heads.

**Changed files:** `server/*` (new), `game/account.cpp`, `online.*`, `online_screens.cpp`, `lobby_screen.cpp`, `core/json.*` (new),
`OnlineSocket.kt` (new), `ContentDownloader.kt`, `MainActivity.kt`, `platform/android_host.*`, `game/game.*`, `screens.cpp`,
`shop_screen.cpp`, `skins_screen.cpp`, `lucky*`, `rank*`, `save_data.*`, `catalog.h`, `finishes.h`, `scenes/props.cpp`, `render/pictures.cpp`,
`render/mesh.*`, `render/textures.*`, `render/scene_renderer.cpp`, `character/gltf_character.cpp`, the tests and the workflow.

## 0.15.0

Ranks, seasons, diamonds, and a new loading picture that can change without a new app.

### New files

| File | What it does |
| --- | --- |
| `game/rank.*` | Points, the ladder with 23 steps, titles, seasons and what they pay |
| `game/rank_screen.cpp` | Badges with more light for every rank, rank page, RANK UP show, end of a season |
| `game/shop_screen.cpp` | The shop for diamonds |
| `game/shine.h` | Rays, seals, sparks and the diamond, used by several screens |
| `assets/pictures/ranks.png`, `tools/build_ranks.py` | Nine badges and five titles, cut out of the owner's picture |
| `assets/pictures/loading.png`, `assets/pictures/loading.txt`, `tools/build_loading.py` | The owner's loading picture without its painted bar, and how it is shown |

### Changed files

- `.github/workflows/android.yml`, `scripts/build_apk.sh` (new): failed downloads are tried again, and the cause of a failed build is shown in a few lines.
- `game/save_data.*`: diamonds, points, season, best steps of older seasons. Old saves begin with 100 diamonds and Bronze I.
- `game/catalog.h`, `game/finishes.h`: things for diamonds: Royal Sun King, Void Mage, Royal Naga backpack, four finishes.
- `game/lucky.*`, `game/lucky_screen.cpp`: a second draw for diamonds with better chances and its own things.
- `game/content.cpp`, `content/catalog.txt`: `diamonds=` and `[season]` in downloads; Jade King, Ruby Mage, two finishes, two seasons.
- `game/backdrop.*`, `game/game.*`: a picture can bring its own logo and say which part must stay visible.
- `game/screens.cpp`: rank plate, diamonds and DIAMOND SHOP in the lobby; rank points after a match; leaving early counts as a loss.
- `game/skins_screen.cpp`: prices in diamonds.
- `render/ui_renderer.*`: shapes can add light and have a color for each corner; no limit for shapes in one picture any more.
- `tests/`: ranks, seasons, diamonds, both draws, and all new screens are played through.

## 0.14.0

A finished picture from the first moment, the Fire Mage is back, and skins and maps come as downloads without a new app.

### New files

| File | What it does |
| --- | --- |
| `assets/pictures/loading.png`, `game/backdrop.*` | The picture on the loading and title screens. It is there in the first frame |
| `assets/characters/mage.glb`, `tools/rig_fire_mage.py` | The Fire Mage of 0.10.0 with hood, flames and black staff, now for the woman |
| `game/content.*` | Reads the downloaded skins, clothes, maps and pictures |
| `kotlin/.../ContentDownloader.kt` | Gets only new files, can pause, checks every file |
| `core/shelfful.h` | Lists that can grow while the game runs |
| `world/map_plan.*` | An island as a text file |
| `content/` | What phones download: islands Angkor Sunrise and Golden Dunes; Moon Warrior, Volcano King, Royal Guard, Frost Mage, Night Angel; four finishes, two blades, two hair colors, a drop style, a backpack, three skies |
| `content/HOWTO.md` | How to add more |
| `scripts/make_content.sh` | Checks and prepares `content` |

### Removed files

`game/data_pack.*`, `GameDataDownloader.kt`, `data/`, `tools/build_data_pack.py` (now `build_skies.py`), `scenes/title_scene.*`.

### Changed files

- `game/game.*`, `game/screens.cpp`: picture on the loading, title and match loading screens; the island is made when a match begins, so the start is shorter; UPDATE window with news; CHANGE MAP in the lobby; a download that breaks the start is left out.
- `game/catalog.h`, `game/finishes.h`, `game/save_data.*`, `game/lucky.*`: lists from the app and the download; each character keeps the own clothes; things from a missing update stay owned.
- `game/skins_screen.cpp`, `scenes/thumbnails.*`, `scenes/hero.*`, `scenes/gear.*`, `scenes/pets.cpp`, `game/match.*`, `character/character_clothing.cpp`: work with any number of clothes and bodies. Bots wear them too.
- `character/gltf_character.*`, `character/gltf.*`: finishes work on the women: her face stays clean, and flames burn in the color of the finish.
- `world/world_map.*`, `world/world_view.*`: islands from a plan. Lighthouse Island is exactly the same as before.
- `platform/`, `MainActivity.kt`, `app/build.gradle.kts`: address of the list and the folder of the download.
- `tests/`: a complete update is downloaded, used and played; every island is walked and checked.

## 0.13.0

A warrior for the man, livelier running and jumping, and names for all clothes.

### New files

| File | What it does |
| --- | --- |
| `assets/characters/angkor.glb` | Angkor Sun Warrior in three forms: 43,000, 11,000 and 3,300 triangles with his sword |
| `tools/rig_warrior.py` | Makes him from a figure of 1,457,000 triangles in one piece and without bones |

### Changed files

- `game/catalog.h`, `game/save_data.*`: clothes may have an own body. The warrior is free and the first choice; an old save with the fire robe changes to him once. The other clothes have names of heroes.
- `game/game.*`, `game/match.*`, `game/skins_screen.cpp`, `scenes/thumbnails.*`: draw him in the lobby, the skins, the small pictures and as one of the bots.
- `character/gltf*`, `scenes/hero.*`: models with an own sword for one hand and with broader shoulders.
- `character/character_clothing.cpp`, `character/character_parts.h`: the Living Flame Robe is now the Fire Warlord: plates of black iron, trousers, an open skirt and dark boots.
- `scenes/hero_motion.*`: running uses the whole body: more lean, turn of the chest, arms and knees. Higher arms and knees in jumps, longer leaps, and a flip in every second jump out of a sprint with free hands.
- `scenes/lobby_scene.cpp`: the ribbon of light ends below the face. `character/character_face.cpp`: a warmer skin for men.
- `game/screens.cpp`, `CREDITS.md`, `README.md`, `scripts/check_apk.sh`, `tools/rig_angel.py`: name the figures, check the file, share code.

## 0.12.1

The man looks like a man, and Snow Angel is drawn in the same way as the man, which works on more phones.

- `character/gltf_character.*`: up to 38 bones go to the GPU as plain numbers, like those of the built-in man, no longer as a picture of floating point numbers. If a phone refuses the full shader, a simple one draws her.
- `game/game.cpp`: a message on the screen says why a character file cannot be used.
- `character/character_hair.cpp`: short hair for men in place of the ponytail, long locks and crown.
- `character/character_face.cpp`: broader jaw and brow, thicker neck, tanned skin; no line in front of the ear.
- `character/character_clothing.cpp`, `character/character_parts.h`: broader shoulders; a short jacket over trousers and tall boots in place of a long robe; no skin through the cloth at the shoulders.
- `character/character_renderer.cpp`, `scenes/hero.cpp`: the mark on the forehead is only for women.

## 0.12.0

A new woman, two gun skins with own bodies, and a signed release build.

### Work for each picture

Counted on a computer, a fight with seven bots nearby:

| | 0.11.0 | 0.12.0 |
| --- | --- | --- |
| Triangles, high | 799,937 | 736,449 |
| Triangles, medium | 623,435 | 559,947 |
| Triangles, low | 360,355 | 340,600 |

### New files

| File | What it does |
| --- | --- |
| `assets/characters/female.glb` | Snow Angel in three forms: 36,000, 9,000 and 2,600 triangles |
| `tools/simplify.cpp`, `tools/rig_angel.py` | Make her from a figure of 500,000 triangles without bones |
| `scripts/make_keystore.sh` | Makes the signing key once and stores it as encrypted GitHub secrets |

### Changed files

- `game/catalog.h`, `game/game.*`, `game/save_data.cpp`, `game/screens.cpp`, `game/skins_screen.cpp`, `game/backpack_screen.cpp`, `scenes/thumbnails.*`: the woman has one own look; clothes and hair are for the man.
- `character/gltf_character.*`, `scenes/hero.cpp`: characters with the bones of the game have forms for the distance and carry the normal swords.
- `game/match.*`: women among the bots look like her.
- `game/finishes.h`, `scenes/guns.*`, `scenes/gear.*`: AK-47 Golden Naga and QBZ Moon Lotus.
- `game/lucky.cpp`, `game/lucky_screen.cpp`: both are shown in the Lucky Draw.
- `.github/workflows/android.yml`: tells when the signing key is missing.
- `app/build.gradle.kts`, `scripts/check_apk.sh`, `README.md`, `CREDITS.md`, `tests/core_tests.cpp`, `tests/battle_tests.cpp`.

## 0.11.0

Two characters with clothes for both, dragons of light on guns, and flowers all over the island.

### Work for each picture

Counted on a computer, a fight with seven bots nearby:

| | 0.9.0 | 0.11.0 |
| --- | --- | --- |
| Draw calls, high | 534 | 372 |
| Triangles, high | 881,230 | 799,937 |
| Triangles, medium | 761,263 | 623,435 |

### Changed files

- `game/catalog.h`, `character/character_clothing.cpp`, `character/character_parts.h`: Male and Female instead of eleven heroes; clothes no longer decide face, eyes and hair. Coat and armor for women, robes for men.
- `game/save_data.*`: remembers the character. Old saves keep their coins, skins and the kind of character they had.
- `game/skins_screen.cpp`, `game/lucky_screen.cpp`, `game/lucky.cpp`, `scenes/thumbnails.*`: MALE and FEMALE buttons, clothes pictures for both, Dragon Light in the Lucky Draw and the slides.
- `game/finishes.h`: three Dragon Light finishes that cannot be bought.
- `render/effects.*`, `render/scene_renderer.*`, `scenes/gear.*`, `scenes/hero.*`: the dragon of light; petals let the sun through.
- `world/world_map.*`, `world/world_view.*`, `scenes/props.*`: Lotus Lake, streets of flower trees, tulips, lotus, petals on the ground. Small flowers have their own distance for detail.
- `game/match.*`: falling petals, bots are men and women in all clothes. `scenes/lobby_scene.cpp`: flower trees, tulips and lotus.
- `game/game.*`: an own model is `male.glb` or `female.glb`.
- `app/build.gradle.kts`, `scripts/check_apk.sh`, `README.md`, `CREDITS.md`, all tests.

### Removed

- `assets/characters/mage.glb` and `tools/rig_fire_mage.py`: the Fire Mage. The Living Flame Robe takes her place.

## 0.10.0

A new hero, the bright earth of 0.6.0, and new running and jumping.

### New files

| File | What it does |
| --- | --- |
| `assets/characters/mage.glb` | Fire Mage: robe of flames, hood, black staff |
| `tools/rig_fire_mage.py` | Gives the frozen model bones, a separate staff and glowing flames |

### Changed files

- `character/gltf.*`, `character/gltf_character.*`: glowing pictures, faster loading, heroes that use the game's own bones, staff, finishes and effects.
- `scenes/hero.*`: both hands hold the staff; it strikes, burns at the tip and hangs on the back in the air, in water and on a ride. Guns swing with the steps.
- `scenes/hero_motion.*`: longer steps with a strong push, shoulders against hips, arms bent; a jump on the spot with knees up, a long leap out of a run, legs that reach for the ground, a landing that bends deeper after a high fall.
- `render/scene_renderer.*`, `render/pictures.*`, `render/mesh.cpp`, `render/textures.*`, `scenes/props.cpp`, `world/world_map.cpp`, `world/world_view.cpp`: grass, roads, rocks, trees and sky of 0.6.0 again. Houses, vehicles and heroes keep the newer light.
- `render/scene_target.cpp`: only strong lights glow, not the blue sky.
- `assets/textures.bin`, `tools/build_textures.py`: without the painted ground and leaves, so smaller.
- `game/catalog.h`, `game/game.*`, `game/match.cpp`, `game/skins_screen.cpp`, `game/screens.cpp`, `scenes/thumbnails.*`, `scenes/lobby_scene.cpp`, `character/character_clothing.cpp`: the new hero in the lobby, the skins and the match.
- `app/build.gradle.kts`, `scripts/check_apk.sh`, `README.md`, `CREDITS.md`, `tests/battle_tests.cpp`.

## 0.9.0

Heroes, world and effects are new, and the game needs much less work from the phone.

### Work for each picture, before and after

Counted on a computer, high graphics, a fight with seven bots nearby:

| | 0.8.0 | 0.9.0 |
| --- | --- | --- |
| Values sent to the graphics driver | 14,744 | 1,163 |
| Shader changes | 1,056 | 117 |
| Draw calls | 984 | 534 |
| Triangles, high | 1,141,034 | 881,230 |
| Triangles, medium | 1,058,650 | 761,263 |

### New files

| File | What it does |
| --- | --- |
| `character/skeleton.*` | 38 bones, springs for hair and clothes, blinking and feelings |
| `character/character_model.*` | Builds the skin over the bones and keeps it on the GPU |
| `character/character_face.cpp` | Head, ears, neck |
| `character/character_hair.cpp` | Hair of many cards, knots, flowers, crowns, earrings, ribbons |
| `character/character_clothing.cpp` | Robes, gowns, armor, sleeves, skirts, boots, and the look of each outfit |
| `character/character_renderer.*` | Shaders for skin, eyes, hair, silk, embroidery, metal and crystal; a light one for weak phones |
| `character/gltf.*` | Reads `.glb` files: JSON, PNG, skin, clips, materials |
| `character/gltf_character.*` | Draws them with PBR light and blends their clips |
| `render/textures.*` | Loads the painted pictures |
| `render/effects.*` | Sparks, petals, snow, crystals, magic circle and ribbons of light |
| `core/quality_governor.h` | Automatic graphics |
| `platform/pc/pc_main.cpp` | The game in a window on Linux |
| `assets/textures.bin`, `tools/build_textures.py` | Painted faces, eyes, hair, embroidery, ground and leaves |

### Changed files

- `render/scene_renderer.*`, `render/shader_program.*`: sends every value once per picture, a light shader for low graphics, painted ground and leaves, effects.
- `render/mesh.cpp`: blossoms get their own picture. `render/pictures.*`: the calculated leaves are gone.
- `scenes/hero.*`: draws the new heroes, their swords and the light around them. `scenes/hero_body.*` is replaced by `character/`.
- `scenes/hero_motion.*`: weapon change, wound, victory, and the air in hair and clothes.
- `scenes/lobby_scene.*`, `scenes/title_scene.cpp`: dark place with blue and purple light for the skins, magic circle.
- `game/catalog.h`: names, colors and stories of the heroes. `game/skins_screen.cpp`: hero card with FRONT, SIDE and BACK.
- `game/game.*`, `game/screens.cpp`, `game/save_data.*`: Graphics > Auto.
- `game/match.*`, `game/bots.*`: light of weapon skins, light when a bot is out, wounds, shorter distances for fine models.
- `world/world_view.cpp`: shorter distances for fine houses and in shadows.
- `CMakeLists.txt`, `app/build.gradle.kts`, `README.md`, `CREDITS.md`, `tests/core_tests.cpp`, `tests/play_tests.cpp`.
