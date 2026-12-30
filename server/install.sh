#!/usr/bin/env bash
# Installs or updates the ToToYo server on a VPS with Debian 12+ or Ubuntu 22.04+. Run it as root:
#   bash install.sh auto                    the domain from last time, at first totoyo.kz.ci
#   bash install.sh play.example.com        another domain, its A record must point to this VPS
#   bash install.sh menu                    the menu, also with the command:  totoyo
#   bash install.sh login                   a link that opens the admin page once
#   bash install.sh telegram                the bot for the login, and who may log in
#   bash install.sh backup                  a backup right now
#   bash install.sh remove                  removes the program, keeps the players
# Run it again with a newer zip to update. Players and settings stay.
set -euo pipefail
cd "$(dirname "$0")"
HOME_DIR="${TOTOYO_HOME:-/opt/totoyo}"
DATA="$HOME_DIR/data"
PORT="${TOTOYO_PORT:-7788}"
UNIT=/etc/systemd/system/totoyo.service
COMMAND=/usr/local/bin/totoyo

say() { printf '\n\033[1;33m%s\033[0m\n' "$*"; }
die() { printf '\n\033[1;31m%s\033[0m\n' "$*" >&2; exit 1; }
[ "$(id -u)" = 0 ] || die "Run this as root:  sudo bash install.sh"

ADMIN="${TOTOYO_ADMIN:-Kimheng22}"   # the Telegram account that may log in
domain() { local d; d="$(tr -d ' \r\n' < "$HOME_DIR/domain.txt" 2>/dev/null || true)"; case "$d" in ""|*.sslip.io) d=totoyo.kz.ci;; esac; echo "$d"; }
program() { TOTOYO_DATA="$DATA" "$HOME_DIR/totoyo-server" "$@"; }
ask_telegram() {
  local who token bot
  echo
  echo "The admin page opens only with the Telegram account @$1."
  echo "It needs a bot of its own, free, one minute:"
  echo "  1. Open  https://t.me/BotFather  and send  /newbot"
  echo "  2. Give it a name, then a username that ends with bot"
  echo "  3. Copy the token that BotFather sends (like 123456789:AAH...)"
  while true; do
    read -rsp "Token of the bot (hidden, empty: later): " token || token=""; echo
    [ -n "$token" ] || { echo "Later:  totoyo  -> Telegram bot"; return 1; }
    # The token goes through the input, so it is never in the list of programs.
    if bot="$(printf '%s\n' "$token" | program telegram "$1")"; then break; fi
  done
  chown totoyo:totoyo "$DATA/telegram.json"; chmod 600 "$DATA/telegram.json"
  echo "Bot @$bot is ready."
}
login_link() {
  local key; key="$(program login)" || die "Could not make a link."
  chown totoyo:totoyo "$DATA/login.key"
  echo "Open this link in your browser. It works once, for 10 minutes. Give it to nobody:"
  printf '\n  https://%s/admin#key=%s\n\n' "$(domain)" "$key"
}
status() {
  local d w; d="$(domain)"
  line() { printf '  %-10s %s\n' "$1" "$2"; }
  say "ToToYo server"
  line Game "$(systemctl is-active totoyo 2>/dev/null || true)"
  line Version "$(cat "$HOME_DIR/version.txt" 2>/dev/null || echo unknown)"
  line Address "https://$d"
  if [ "$(curl -fsS --max-time 8 "https://$d/health" 2>/dev/null)" = ok ]; then line Internet "works"; else line Internet "DOES NOT ANSWER: is the domain pointing to this VPS?"; fi
  w="$(journalctl -u totoyo --no-pager -o cat 2>/dev/null | grep 'Telegram login:' | tail -n 1 || true)"
  line Telegram "${w#Telegram login: }"
  line Memory "$(free -m 2>/dev/null | awk '/^Mem/{print $3" of "$2" MB"}')"
  line Disk "$(df -h "$HOME_DIR" 2>/dev/null | awk 'NR==2{print $3" of "$2" used"}')"
  line Backup "$(ls -1t "$HOME_DIR"/backups/totoyo-*.tar.gz 2>/dev/null | head -n 1 | xargs -r basename)"
}
menu() {
  local n
  while true; do
    printf '\n\033[1;33m  ToToYo\033[0m   https://%s\n\n' "$(domain)"
    cat <<'LIST'
   1  Status
   2  Login link for the admin page
   3  Telegram bot for the login
   4  Restart the game server
   5  Stop the game server
   6  Start the game server
   7  Live log (end with Ctrl+C)
   8  Backup now
   9  List of backups
   0  Close

LIST
    read -rp "Number: " n || return 0
    # A step that fails shows why, and the menu goes on.
    case "$n" in
      1) (status) || true;;
      2) (login_link) || true;;
      3) (telegram_again) || true;;
      4) systemctl restart totoyo && echo "Restarted. Players connect again by themselves." || true;;
      5) read -rp "All players lose the connection. Write yes: " n || n=""; if [ "$n" = yes ]; then systemctl stop totoyo && echo "Stopped." || true; fi;;
      6) systemctl start totoyo && echo "Started." || true;;
      7) trap : INT; journalctl -u totoyo -n 40 -f || true; trap - INT;;
      8) (backup) || true;;
      9) ls -lht "$HOME_DIR"/backups 2>/dev/null || echo "No backups yet";;
      0|q|exit) return 0;;
      *) echo "Write a number from the list";;
    esac
  done
}
telegram_again() {
  if ask_telegram "$ADMIN"; then systemctl restart totoyo; echo "Now log in:  https://$(domain)/admin"; fi
}
backup() {
  mkdir -p "$HOME_DIR/backups"; chmod 700 "$HOME_DIR/backups"
  local to; to="$HOME_DIR/backups/totoyo-$(date +%Y%m%d-%H%M%S).tar.gz"
  # game.db only grows at its end, so a copy of a running server is good.
  tar -C "$HOME_DIR" --exclude=data/published --exclude=data/shipped --exclude=data/content --exclude=data/telegram.json --exclude=data/login.key --warning=no-file-changed -czf "$to" data || [ $? = 1 ]
  ls -1t "$HOME_DIR"/backups/totoyo-*.tar.gz | tail -n +15 | xargs -r rm -f
  # Skins, maps and pictures are large and change seldom: one copy, and the one before.
  local all="$HOME_DIR/backups/content.tar"
  if [ -d "$DATA/content" ] && { [ ! -f "$all" ] || [ -n "$(find "$DATA/content" -newer "$all" -print -quit)" ]; }; then
    tar -C "$HOME_DIR" -cf "$all.new" data/content
    [ ! -f "$all" ] || mv -f "$all" "$HOME_DIR/backups/content-before.tar"
    mv -f "$all.new" "$all"
  fi
  echo "Backup: $to"
}

# After every Publish the new files go to Cloudflare. The timer is for days when the net was away.
cloud_units() {
  cat > /etc/systemd/system/totoyo-cloudflare.service <<EOF
[Unit]
Description=Game files of ToToYo to Cloudflare
After=network-online.target
[Service]
Type=oneshot
Environment=TOTOYO_HOME=$HOME_DIR
ExecStart=/usr/bin/python3 -I $HOME_DIR/cloudflare/cloudflare.py sync
TimeoutStartSec=1800
Nice=10
ProtectSystem=strict
ReadWritePaths=$HOME_DIR/cloudflare
ProtectHome=yes
PrivateTmp=yes
PrivateDevices=yes
NoNewPrivileges=yes
RestrictAddressFamilies=AF_INET AF_INET6 AF_UNIX
EOF
  cat > /etc/systemd/system/totoyo-cloudflare.path <<EOF
[Unit]
Description=Watches the published update of ToToYo
[Path]
PathChanged=$DATA/published/content-1.txt
[Install]
WantedBy=multi-user.target
EOF
  cat > /etc/systemd/system/totoyo-cloudflare.timer <<EOF
[Unit]
Description=Game files of ToToYo to Cloudflare
[Timer]
OnBootSec=3min
OnUnitInactiveSec=15min
[Install]
WantedBy=timers.target
EOF
  systemctl daemon-reload
  systemctl enable totoyo-cloudflare.path totoyo-cloudflare.timer >/dev/null 2>&1
  systemctl restart totoyo-cloudflare.path totoyo-cloudflare.timer
}
cloud_stop() {
  systemctl disable --now totoyo-cloudflare.path totoyo-cloudflare.timer 2>/dev/null || true
  rm -f /etc/systemd/system/totoyo-cloudflare.{service,path,timer}
  systemctl daemon-reload
}

case "${1:-}" in
  "") sed -n '2,10p' "$0" | sed 's/^# \{0,1\}//'; exit 1;;
  menu|status|login|telegram|password) [ -x "$HOME_DIR/totoyo-server" ] || die "The server is not installed yet.";;&
  menu) menu; exit 0;;
  status) status; exit 0;;
  login) login_link; exit 0;;
  telegram) telegram_again; exit 0;;
  password) echo "There are no admin passwords any more: the login goes through Telegram."; login_link; exit 0;;
  backup) backup; exit 0;;
  cloudflare)
    [ -f "$HOME_DIR/cloudflare/cloudflare.py" ] && grep -q TOTOYO_CLOUD "$UNIT" 2>/dev/null || die "Update the server first, with the newest ToToYo-server.zip."
    command -v python3 >/dev/null || { apt-get update -q; apt-get install -y -q python3 ca-certificates; }
    TOTOYO_HOME="$HOME_DIR" python3 -I "$HOME_DIR/cloudflare/cloudflare.py" setup || die "Cloudflare is not connected yet. The game goes on as before."
    cloud_units; exit 0;;
  cloudflare-off) cloud_stop; TOTOYO_HOME="$HOME_DIR" python3 -I "$HOME_DIR/cloudflare/cloudflare.py" off; exit 0;;
  cloudflare-status) TOTOYO_HOME="$HOME_DIR" python3 -I "$HOME_DIR/cloudflare/cloudflare.py" status; exit 0;;
  remove)
    cloud_stop; rm -f "$HOME_DIR/cloudflare/token.json" "$HOME_DIR/cloudflare/ready.txt"
    systemctl disable --now totoyo.service totoyo-backup.timer 2>/dev/null || true
    rm -f "$COMMAND" "$UNIT" /etc/systemd/system/totoyo-backup.{service,timer} /etc/nginx/sites-enabled/totoyo /etc/caddy/totoyo.caddy
    sed -i '\#^import /etc/caddy/totoyo.caddy#d' /etc/caddy/Caddyfile 2>/dev/null || true
    systemctl daemon-reload
    systemctl reload nginx 2>/dev/null || systemctl reload caddy 2>/dev/null || true
    echo "Removed. The players are still in $DATA"; exit 0;;
esac

command -v apt-get >/dev/null || die "This script needs Debian or Ubuntu."
command -v systemctl >/dev/null || die "This script needs systemd."
[ -f Cargo.toml ] && [ -f src/main.rs ] || die "Run it inside the folder of the server zip."
export DEBIAN_FRONTEND=noninteractive

DOMAIN="$1"
SAVED="$HOME_DIR/domain.txt"
apt-get install -y -q curl ca-certificates >/dev/null
IP="$(curl -4 -fsS --max-time 10 https://api.ipify.org || true)"
[[ "$IP" =~ ^[0-9]+\.[0-9]+\.[0-9]+\.[0-9]+$ ]] || IP=""
if [ "$DOMAIN" = auto ]; then
  # An update keeps the domain that was chosen before.
  DOMAIN="$(tr -d ' \r\n' < "$SAVED" 2>/dev/null || true)"
  # Names made of the IP are from versions before 0.30.1.
  case "$DOMAIN" in ""|*.sslip.io) DOMAIN=totoyo.kz.ci;; esac
fi
DOMAIN="$(printf %s "$DOMAIN" | tr 'A-Z' 'a-z')"
[[ "$DOMAIN" =~ ^[A-Za-z0-9]([A-Za-z0-9-]*[A-Za-z0-9])?(\.[A-Za-z0-9-]+)+$ ]] || die "This is no domain: $DOMAIN"
[[ ! "$DOMAIN" =~ ^[0-9.]+$ ]] || die "Write a domain, not an IP address."
# The domain is the only address of the game, so it must work before anything is changed here.
if [ -n "$IP" ]; then
  POINTS="$(getent ahostsv4 "$DOMAIN" 2>/dev/null | awk '{print $1}' | sort -u | tr '\n' ' ' || true)"
  if [ -z "$POINTS" ]; then
    say "$DOMAIN points to nothing yet"
    echo "Open the DNS page of your domain and add:   type A,   name $DOMAIN,   value $IP"
    die "Nothing was changed. Do this first, wait some minutes, then run this again."
  elif [[ " $POINTS" != *" $IP "* ]]; then
    # That is fine if a proxy like Cloudflare stands between.
    if [ "$(curl -fsS --max-time 10 "https://$DOMAIN/health" 2>/dev/null)" != ok ] && ! curl -sI --max-time 10 "http://$DOMAIN/" 2>/dev/null | grep -qi '^server: *cloudflare'; then
      say "$DOMAIN points to ${POINTS% }, not to this VPS ($IP)"
      die "Nothing was changed. Correct it on the DNS page of your domain: type A, value $IP. Then run this again."
    fi
  fi
fi

say "1/6  Programs"
apt-get update -q
apt-get install -y -q curl ca-certificates build-essential openssl
new_enough() { command -v cargo >/dev/null && [ "$(printf '1.63\n%s\n' "$(rustc --version | grep -oE '[0-9]+\.[0-9]+' | head -n1)" | sort -V | head -n1)" = 1.63 ]; }
if ! new_enough; then apt-get install -y -q cargo rustc; fi
new_enough || die "The Rust of this system is too old. Use Debian 12+, Ubuntu 22.04+, or install Rust from https://rustup.rs and run this again."

say "2/6  Building the server (one or two minutes)"
cargo build --release --offline
id totoyo >/dev/null 2>&1 || useradd --system --home-dir "$HOME_DIR" --shell /usr/sbin/nologin totoyo
mkdir -p "$DATA"
if [ -f "$DATA/game.db" ]; then backup; fi

say "3/6  Installing to $HOME_DIR"
install -m 755 target/release/totoyo-server "$HOME_DIR/totoyo-server.new"
mv -f "$HOME_DIR/totoyo-server.new" "$HOME_DIR/totoyo-server"
install -m 755 install.sh "$HOME_DIR/install.sh"
sed -n 's/^version = "\(.*\)"/\1/p' Cargo.toml | head -n 1 > "$HOME_DIR/version.txt"
# The command  totoyo  shows the menu.
printf '#!/bin/bash\n[ "$(id -u)" = 0 ] || exec sudo "$0" "$@"\nexport TOTOYO_HOME=%q\nexec bash %q "${@:-menu}"\n' "$HOME_DIR" "$HOME_DIR/install.sh" > "$COMMAND.new"
chmod 755 "$COMMAND.new"; mv -f "$COMMAND.new" "$COMMAND"
mkdir -p "$HOME_DIR/cloudflare"; chown root:root "$HOME_DIR/cloudflare"; chmod 755 "$HOME_DIR/cloudflare"
install -m 644 cloudflare.py "$HOME_DIR/cloudflare/cloudflare.py"
# The skins, maps and game data of this version. The server takes what is new and publishes it when it starts.
# What the admin changed is never touched.
if [ -d content ]; then
  rm -rf "$DATA/shipped.copy"; cp -r content "$DATA/shipped.copy"
  rm -rf "$DATA/shipped"; mv "$DATA/shipped.copy" "$DATA/shipped"
fi
chown -R totoyo:totoyo "$DATA"; chmod 700 "$DATA"

cat > "$UNIT" <<EOF
[Unit]
Description=ToToYo game server
After=network-online.target
Wants=network-online.target

[Service]
User=totoyo
Group=totoyo
Environment=TOTOYO_DATA=$DATA
Environment=TOTOYO_LISTEN=127.0.0.1:$PORT
Environment=TOTOYO_CLOUD=$HOME_DIR/cloudflare/ready.txt
ExecStart=$HOME_DIR/totoyo-server run
Restart=always
RestartSec=1
LimitNOFILE=100000
TasksMax=infinity
# It can write only its own folder.
ProtectSystem=strict
ReadWritePaths=$DATA
ProtectHome=yes
PrivateTmp=yes
PrivateDevices=yes
NoNewPrivileges=yes
ProtectKernelTunables=yes
ProtectKernelModules=yes
ProtectControlGroups=yes
RestrictAddressFamilies=AF_INET AF_INET6 AF_UNIX
RestrictNamespaces=yes
LockPersonality=yes
MemoryDenyWriteExecute=yes
CapabilityBoundingSet=
SystemCallFilter=@system-service

[Install]
WantedBy=multi-user.target
EOF
cat > /etc/systemd/system/totoyo-backup.service <<EOF
[Unit]
Description=Backup of the ToToYo players
[Service]
Type=oneshot
ExecStart=/bin/bash $HOME_DIR/install.sh backup
EOF
cat > /etc/systemd/system/totoyo-backup.timer <<EOF
[Unit]
Description=Every night
[Timer]
OnCalendar=*-*-* 04:10:00
Persistent=true
[Install]
WantedBy=timers.target
EOF
systemctl daemon-reload
systemctl enable totoyo.service totoyo-backup.timer >/dev/null 2>&1
systemctl restart totoyo.service
systemctl start totoyo-backup.timer
if [ -f "$HOME_DIR/cloudflare/token.json" ]; then cloud_units; fi
for _ in $(seq 20); do curl -fsS "http://127.0.0.1:$PORT/health" >/dev/null 2>&1 && break; sleep 0.5; done
curl -fsS "http://127.0.0.1:$PORT/health" >/dev/null || { journalctl -u totoyo -n 20 --no-pager; die "The server did not start, see above."; }

say "4/6  Web server and certificate for $DOMAIN"
if command -v ufw >/dev/null && ufw status 2>/dev/null | grep -q "Status: active"; then ufw allow 80/tcp >/dev/null; ufw allow 443/tcp >/dev/null; fi
holder() { ss -ltnpH "sport = :$1" 2>/dev/null | grep -oE '\(\("[^"]+' | head -n1 | cut -c4- || true; }
ON443="$(holder 443)"; ON80="$(holder 80)"
if [ "$ON80" = nginx ] || [ "$ON443" = nginx ]; then
  # A website runs here already: ToToYo gets its own name beside it.
  cat > /etc/nginx/sites-available/totoyo <<EOF
server {
    listen 80;
    server_name $DOMAIN;
    client_max_body_size 65m;
    location / {
        proxy_pass http://127.0.0.1:$PORT;
        proxy_http_version 1.1;
        proxy_set_header Upgrade \$http_upgrade;
        proxy_set_header Connection \$totoyo_connection;
        proxy_set_header Host \$host;
        proxy_set_header X-Forwarded-For \$remote_addr;
        proxy_set_header X-Forwarded-Proto \$scheme;
        proxy_buffering off;
        proxy_read_timeout 120s;
        tcp_nodelay on;
    }
}
EOF
  printf 'map $http_upgrade $totoyo_connection {\n    default upgrade;\n    "" close;\n}\n' > /etc/nginx/conf.d/totoyo-map.conf
  mkdir -p /etc/nginx/sites-enabled
  ln -sf ../sites-available/totoyo /etc/nginx/sites-enabled/totoyo
  grep -rqs "sites-enabled" /etc/nginx/nginx.conf || cp /etc/nginx/sites-available/totoyo /etc/nginx/conf.d/totoyo.conf
  nginx -t && systemctl reload nginx
  apt-get install -y -q certbot python3-certbot-nginx
  certbot --nginx -d "$DOMAIN" --non-interactive --agree-tos --register-unsafely-without-email --redirect --keep-until-expiring ||
    die "No certificate for $DOMAIN, so the game cannot connect. Does it point to this VPS? Correct it and run this script again."
elif { [ -z "$ON80" ] || [ "$ON80" = caddy ]; } && { [ -z "$ON443" ] || [ "$ON443" = caddy ]; }; then
  if ! command -v caddy >/dev/null; then
    apt-get install -y -q caddy || {
      apt-get install -y -q gnupg debian-keyring debian-archive-keyring apt-transport-https
      curl -fsSL https://dl.cloudsmith.io/public/caddy/stable/gpg.key | gpg --dearmor --yes -o /usr/share/keyrings/caddy-stable-archive-keyring.gpg
      curl -fsSL https://dl.cloudsmith.io/public/caddy/stable/debian.deb.txt > /etc/apt/sources.list.d/caddy-stable.list
      apt-get update -q; apt-get install -y -q caddy
    }
  fi
  printf '%s {\n    encode gzip\n    reverse_proxy 127.0.0.1:%s\n}\n' "$DOMAIN" "$PORT" > /etc/caddy/totoyo.caddy
  # The page that Caddy shows after its installation is not needed.
  if ! grep -q '^import /etc/caddy/totoyo.caddy' /etc/caddy/Caddyfile 2>/dev/null; then
    if grep -q 'root \* /usr/share/caddy' /etc/caddy/Caddyfile 2>/dev/null; then mv /etc/caddy/Caddyfile /etc/caddy/Caddyfile.old; fi
    echo 'import /etc/caddy/totoyo.caddy' >> /etc/caddy/Caddyfile
  fi
  systemctl enable caddy >/dev/null 2>&1 || true
  systemctl restart caddy
else
  die "The ports 80 and 443 belong to another program (80: ${ON80:-free}, 443: ${ON443:-free}).
Move that program to another port, or let its web server send $DOMAIN to http://127.0.0.1:$PORT (with WebSocket)."
fi

echo "$DOMAIN" > "$SAVED"

say "5/6  Login with Telegram"
# From versions with passwords.
rm -f "$DATA/admins.json"
if [ -s "$DATA/telegram.json" ]; then echo "The bot is set up already. To change it:  totoyo"
elif [ -t 0 ]; then if ask_telegram "$ADMIN"; then systemctl restart totoyo.service; fi
else echo "Not set up yet. Write:  totoyo"; fi

say "6/6  Test"
OK=0
for _ in $(seq 30); do if [ "$(curl -fsS --max-time 5 "https://$DOMAIN/health" 2>/dev/null)" = ok ]; then OK=1; break; fi; sleep 2; done
if [ $OK = 1 ]; then
  say "Ready!"
else
  say "The server runs, but https://$DOMAIN does not answer yet."
  echo "Check that $DOMAIN points to this VPS and that the ports 80 and 443 are open at your provider."
  echo "Caddy tells more:  journalctl -u caddy -n 30"
fi
if [ "$DOMAIN" != totoyo.kz.ci ]; then echo "The app must know this domain. In Termux:  bash ~/storage/downloads/push-totoyo.sh server $DOMAIN"; fi
cat <<EOF
Admin page:   https://$DOMAIN/admin
Menu:         write  totoyo  on this VPS
Backups:      $HOME_DIR/backups, every night, the last 14
EOF
if [ ! -s "$DATA/telegram.json" ]; then echo; login_link; fi
