# ToToYo server

Matches with real players, accounts, friends, shop, events, seasons, updates and the admin page. Rust, only the standard library: nothing is
downloaded for the build. Needs a VPS with Debian 12+ or Ubuntu 22.04+, 1 GB of memory is enough.

## Install from Termux

1. `pkg install openssh`
2. Put `ToToYo-server.zip` and `vps-totoyo.sh` into Downloads.
3. The domain `totoyo.kz.ci` must have an A record that points to the VPS. It is the only address of the game.
   `bash ~/storage/downloads/vps-totoyo.sh`, or with another domain `VPS=address-of-the-vps bash ~/storage/downloads/vps-totoyo.sh play.example.com`.
4. Give the token of a new Telegram bot when it asks (from https://t.me/BotFather). Only `@Kimheng22` can log in to the admin page.
5. Only for another domain: `bash ~/storage/downloads/push-totoyo.sh server play.example.com` writes the address into the app and builds it.

## Install on the VPS itself

    unzip ToToYo-server.zip && cd ToToYo-server
    sudo bash install.sh play.example.com        # or: auto

Run it again with a newer zip to update. Players and settings stay. New game data in the zip is published by itself; what you
changed or deleted in the admin page stays like you left it. If nginx runs already, ToToYo gets its own site beside the
others. Otherwise Caddy is installed. Both get a free certificate.

    totoyo                                       # the menu: status, login link, Telegram bot, restart, log, backup
    bash /opt/totoyo/install.sh backup           # backup now (one is made every night in /opt/totoyo/backups:
                                                 # players: the last 14, content.tar: skins and maps)
    bash /opt/totoyo/install.sh remove           # removes the program, keeps the players

## Game files on Cloudflare (free plan)

Skins, maps, pictures and sounds can come from Cloudflare instead of the VPS. Accounts, the admin page, matches and voice stay on the VPS.
No domain and no bank card is needed. The files are a Worker that has only files, with the address `totoyo-files.NAME.workers.dev`.

    bash /opt/totoyo/install.sh cloudflare         # asks for a token (Cloudflare > My Profile > API Tokens > "Edit Cloudflare Workers")
    bash /opt/totoyo/install.sh cloudflare-status
    bash /opt/totoyo/install.sh cloudflare-off     # everything from the VPS again

- After **Publish** new files are sent by themselves. Until they are checked there, phones get them from the VPS.
- The phone asks the VPS for a file and is sent on to Cloudflare. If that does not work for it, it gets the file from the VPS. No new app is needed.
- Files over 25 MB stay on the VPS, that is the limit of Cloudflare.
- The token is only in `/opt/totoyo/cloudflare/token.json`. Only root can read it, the game server can not, and it is in no backup.
- `python3 test/cloudflare_test.py` checks the program against a pretended Cloudflare.

## Admin page

`https://YOUR-DOMAIN/admin`

| Page | What it does |
| --- | --- |
| Home | Players online, new accounts, matches, top-ups |
| CPU, RAM, disk | What the VPS does: processor, memory, storage, bandwidth now, of each day and of the month, with lines of the last 24 hours |
| Look in 3D | Clothes, skins, backpacks, blades and hair like in the game. Turn with one finger, larger with two. The same view is in the skin maker, in Skins & items, in the shop and at the zip upload |
| Ads at the start | Moving pictures of new skins that open when the game starts. Up to 5, with own pictures or a skin of the game |
| Slides, Loading picture | Pictures of the lobby and of the start. Any photo works, the page cuts it to size |
| Skin maker | A skin from a picture or from colors and a pattern, with matching clothes, backpack, blade and hair |
| Upload a zip | Pictures, GLB models and skin code (TXT or JSON) in one zip. The page sorts them, checks them and shows what it found |
| Effect studio | Own GLSL code for skins, weapons, clothes, the wheel and the boxes, with a live picture, sliders and a check for phones. `CONTENT.md` has all words |
| Lucky wheel, Lucky boxes | Price, prizes, chances, dates, and how they look and move: shape, colors, movement, kind of box, effects. Players always see the chances |
| Anti-cheat | Who did something strange, what it was, and what the server does by itself |
| Players | Search by name or ID, give or take coins and diamonds, block, new password |
| Top-up orders | "Money is here" gives the diamonds. Do that only after you have seen the money |
| Diamond packs, Shop prices, Lucky draw | Prices, chances, on, off and the date when it ends |
| Events, Seasons | Sales, gifts, more points, with first and last day |
| Skins & items, Maps, Files & update | New things for the app. **Publish** sends them to all players |
| Settings | Closed for work, message for all, text for payments, lowest app version |
| Logins & log | Browsers that are logged in, and what was changed |

When something is changed but not on the phones yet, a red bar shows **Publish**. Prices, wheel, boxes, events and the texts of slides are on the phones at
once; new pictures, skins and maps need **Publish**. Things that are off in the shop can still be a prize of the wheel or a box: that makes them special.

The 3D view uses the real models and light programs of the app. After changes of models in the app, make them new: build `show_export` (in `app/src/main/cpp/tests`),
run `show_export app/src/main/assets /tmp/show`, then `python3 scripts/pack_show.py /tmp/show server/web/show`. The folder is only in `ToToYo-server.zip`.

Texts for the game may only have English letters: the font of the game has no Khmer yet.

## New versions of the app

**App update** on the admin page takes `ToToYo-release-apk.zip` from GitHub Actions, or the APK in it, up to 64 MB.
Phones with an older build see the update screen. The files are in the folder `app` of the data.

| Address | What |
| --- | --- |
| `/app/PACKAGE.txt` | Newest version of this app, for the phones |
| `/app/SUM.apk` | The file |
| `/app/ToToYo.apk` | Always the newest one, for new players |

## Login

- There are no admin names and passwords. The page opens Telegram, the bot sends a code of 6 numbers, and the page takes it together with a key of this browser. A link from somebody else opens nothing.
- The first login ties the admin to the number of the Telegram account. If the username goes to another person one day, that person can not log in.
- The page does not show who the admin is, and the bot does not answer strangers.
- "Remember me" keeps the login for 30 days, also after a restart of the server. Without it: 12 hours, or until the browser is closed.
- If Telegram does not work: `totoyo login` on the VPS makes a link that opens the page once.
- The bot must be a new one, only for this. Its token is in `/opt/totoyo/data/telegram.json` and in no backup.

## Matches

A room holds 32 fighters. Players with the same map and team size meet, first those of about the same rank. The room waits 25 seconds, then bots fill the free places. One phone moves the bots; if it leaves, another one goes on. The
data of a match is about 5 kB per second for each player. The app needs version 0.17.0 for it; older ones still play with bots.

## Game data

All data of the game is only here, nothing is on GitHub. The app is small: its first start downloads about 58 MB from here (`/content`).
For 1000 new players that is 58 GB, so check the traffic of your VPS. While the server is off, new players cannot start; who has the
data already plays offline. `CONTENT.md` explains how to make skins, maps and pictures. The installer makes a backup of the data every night.

## Protection

- Only HTTPS and WSS. The program itself listens only inside the VPS.
- Passwords are stored as PBKDF2 (600 000 rounds), logins as a hash. Nobody can read them, also not the admin.
- Limits for wrong passwords, new accounts and messages for each address.
- The app is never trusted: prices, prizes, chances and points are decided here. Results of matches are checked for what is possible.
  In a match the server checks speed, damage, range and who can have hit whom, and decides place, knockouts and prizes itself.
  Each phone still moves its own fighter, so this stops simple cheats, not every one.
- Who is knocked down is helped up by the server: it measures the 5 seconds and the distance, so a changed app cannot stand up by itself.
- Blocked players: their messages, voices and requests are stopped here.
- **Anti-cheat.** Strange things give a player points: jumps, speed, flying, damage, range, rate of fire, almost only headshots, not dying, skins that are
  not owned, a clock that runs too fast, a changed app, a cheat tool in the app. Points fall to half in 3 days. 10 points in one match: out of the match.
  40 points: a ban for some days, if you choose it. Skins that are not owned are not shown to anybody.
- **App key.** The app tells the SHA-256 of its signing key. The server knows the keys of the APKs under App update, and the ones you add (Google Play signs
  again: Play Console, App signing). "Do not let it in" closes the door for other apps, also for all before 0.31. A clever cheater can lie here too.
- **iPhones.** Every iPhone app is signed by the one who installs it, so it says only "ios" and nothing can be checked. They may always come in. A cheater could
  pretend to be one: with "Do not let it in" you can take the mark away from "iPhones may always come in", then no iPhone plays.
- Effects are only math: no loops without an end, no pictures from outside, and a limit for the work. The server checks that, also for zips.
- The admin page has its own login, a strict browser policy and a log of all changes. Use a long password.
- The service runs as its own user and may write only its own folder.

## Tests

    cargo test
    TOTOYO_DATA=/tmp/data cargo run -- run
    node test/play.mjs http://127.0.0.1:7788 "$(TOTOYO_DATA=/tmp/data cargo run -q -- login)"      # Node 22
    node test/login.mjs target/release/totoyo-server      # the Telegram login, with a pretended Telegram
    node test/effects.mjs ../app/src/main/cpp             # the effects are the same on the page and in the game
