# ToToYo server

Accounts, friends, shop, events, seasons, updates and the admin page. Rust, only the standard library: nothing is
downloaded for the build. Needs a VPS with Debian 12+ or Ubuntu 22.04+, 1 GB of memory is enough.

## Install from Termux

1. `pkg install openssh`
2. Put `ToToYo-server.zip` and `vps-totoyo.sh` into Downloads.
3. `bash ~/storage/downloads/vps-totoyo.sh 1.2.3.4 play.example.com` (IP of the VPS, then your domain).
   Without a domain leave it out: the free name `1-2-3-4.sslip.io` is used.
4. Choose the admin name and password when it asks.
5. `bash ~/storage/downloads/push-totoyo.sh server play.example.com` tells the app about it.

## Install on the VPS itself

    unzip ToToYo-server.zip && cd ToToYo-server
    sudo bash install.sh play.example.com        # or: auto

Run it again with a newer zip to update. Players and settings stay. If nginx runs already, ToToYo gets its own site beside the
others. Otherwise Caddy is installed. Both get a free certificate.

    bash /opt/totoyo/install.sh password         # new admin password
    bash /opt/totoyo/install.sh backup           # backup now (one is made every night)
    bash /opt/totoyo/install.sh remove           # removes the program, keeps the players

## Admin page

`https://YOUR-DOMAIN/admin`

| Page | What it does |
| --- | --- |
| Dashboard | Players online, new accounts, matches, top-ups |
| Players | Search by name or ID, give or take coins and diamonds, block, new password |
| Top-up orders | "Money is here" gives the diamonds. Do that only after you have seen the money |
| Diamond packs, Shop prices, Lucky draw | Prices, chances, on, off and the date when it ends |
| Events, Seasons | Sales, gifts, more points, with first and last day |
| Skins & items, Maps, Files & update | New things for the app. **Publish** sends them to all players |
| Settings | Closed for work, message for all, text for payments, lowest app version |
| Admins & log | Who may come in, and who changed what |

Texts for the game may only have English letters: the font of the game has no Khmer yet.

## Protection

- Only HTTPS and WSS. The program itself listens only inside the VPS.
- Passwords are stored as PBKDF2 (600 000 rounds), logins as a hash. Nobody can read them, also not the admin.
- Limits for wrong passwords, new accounts and messages for each address.
- The app is never trusted: prices, prizes, chances and points are decided here. Results of matches are checked for what is possible.
  A changed app could still send results that look normal, because matches run on the phone.
- The admin page has its own login, a strict browser policy and a log of all changes. Use a long password.
- The service runs as its own user and may write only its own folder.

## Tests

    cargo test
    TOTOYO_DATA=/tmp/data cargo run -- admin boss      # password by input
    TOTOYO_DATA=/tmp/data cargo run -- run
    node test/play.mjs http://127.0.0.1:7788 boss THE-PASSWORD      # Node 22
