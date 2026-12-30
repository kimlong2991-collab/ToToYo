# ToToYo server

Matches with real players, accounts, friends, shop, events, seasons, updates and the admin page. Rust, only the standard library: nothing is
downloaded for the build. Needs a VPS with Debian 12+ or Ubuntu 22.04+, 1 GB of memory is enough.

## Install from Termux

1. `pkg install openssh`
2. Put `ToToYo-server.zip` and `vps-totoyo.sh` into Downloads.
3. `bash ~/storage/downloads/vps-totoyo.sh 1.2.3.4 play.example.com` (IP of the VPS, then your domain).
   Without a domain leave it out: the free name `1-2-3-4.sslip.io` is used.
4. Choose the admin name and password when it asks.
5. `bash ~/storage/downloads/push-totoyo.sh server play.example.com` writes the address into the app and builds it.

## Install on the VPS itself

    unzip ToToYo-server.zip && cd ToToYo-server
    sudo bash install.sh play.example.com        # or: auto

Run it again with a newer zip to update. Players and settings stay. New game data in the zip is published by itself; what you
changed or deleted in the admin page stays like you left it. If nginx runs already, ToToYo gets its own site beside the
others. Otherwise Caddy is installed. Both get a free certificate.

    bash /opt/totoyo/install.sh password         # new admin password
    bash /opt/totoyo/install.sh backup           # backup now (one is made every night in /opt/totoyo/backups:
                                                 # players: the last 14, content.tar: skins and maps)
    bash /opt/totoyo/install.sh remove           # removes the program, keeps the players

## Admin page

`https://YOUR-DOMAIN/admin`

| Page | What it does |
| --- | --- |
| Home | Players online, new accounts, matches, top-ups |
| Slides, Loading picture | Pictures of the lobby and of the start. Any photo works, the page cuts it to size |
| Skin maker | A skin from a picture or from colors and a pattern, with matching clothes, backpack, blade and hair |
| Upload a zip | Pictures, GLB models and skin code (TXT or JSON) in one zip. The page sorts them, checks them and shows what it found |
| Lucky wheel, Lucky boxes | Price, prizes, chances, dates. Players always see the chances |
| Players | Search by name or ID, give or take coins and diamonds, block, new password |
| Top-up orders | "Money is here" gives the diamonds. Do that only after you have seen the money |
| Diamond packs, Shop prices, Lucky draw | Prices, chances, on, off and the date when it ends |
| Events, Seasons | Sales, gifts, more points, with first and last day |
| Skins & items, Maps, Files & update | New things for the app. **Publish** sends them to all players |
| Settings | Closed for work, message for all, text for payments, lowest app version |
| Admins & log | Who may come in, and who changed what |

When something is changed but not on the phones yet, a red bar shows **Publish**. Prices, wheel, boxes, events and the texts of slides are on the phones at
once; new pictures, skins and maps need **Publish**. Things that are off in the shop can still be a prize of the wheel or a box: that makes them special.

Texts for the game may only have English letters: the font of the game has no Khmer yet.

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
- The admin page has its own login, a strict browser policy and a log of all changes. Use a long password.
- The service runs as its own user and may write only its own folder.

## Tests

    cargo test
    TOTOYO_DATA=/tmp/data cargo run -- admin boss      # password by input
    TOTOYO_DATA=/tmp/data cargo run -- run
    node test/play.mjs http://127.0.0.1:7788 boss THE-PASSWORD      # Node 22
