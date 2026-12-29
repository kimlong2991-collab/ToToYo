#!/usr/bin/env bash
# Installs or updates the ToToYo server on a VPS with Debian 12+ or Ubuntu 22.04+. Run it as root:
#   bash install.sh play.example.com        your own domain, its A record must point to this VPS
#   bash install.sh auto                    without a domain: uses the free name <ip>.sslip.io
#   bash install.sh password                a new password for an admin
#   bash install.sh backup                  a backup right now
#   bash install.sh remove                  removes the program, keeps the players
# Run it again with a newer zip to update. Players and settings stay.
set -euo pipefail
cd "$(dirname "$0")"
HOME_DIR="${TOTOYO_HOME:-/opt/totoyo}"
DATA="$HOME_DIR/data"
PORT="${TOTOYO_PORT:-7788}"
UNIT=/etc/systemd/system/totoyo.service

say() { printf '\n\033[1;33m%s\033[0m\n' "$*"; }
die() { printf '\n\033[1;31m%s\033[0m\n' "$*" >&2; exit 1; }
[ "$(id -u)" = 0 ] || die "Run this as root:  sudo bash install.sh"

ask_admin() {
  local name pass again
  read -rp "Admin name (like boss): " name
  while true; do
    read -rsp "Admin password, 10 signs or more (hidden, empty: make one for me): " pass; echo
    if [ -z "$pass" ]; then
      pass="$(head -c 100 /dev/urandom | base64 | tr -dc 'A-Za-z0-9' | head -c 18)"
      echo "Your password:  $pass   <- write it down now, it is not shown again"
    else
      read -rsp "Again: " again; echo
      [ "$pass" = "$again" ] || { echo "They are not the same."; continue; }
    fi
    # The password goes through the input, so it is never in the list of programs.
    if printf '%s\n' "$pass" | TOTOYO_DATA="$DATA" "$HOME_DIR/totoyo-server" admin "$name"; then break; fi
    read -rp "Admin name: " name
  done
  chown totoyo:totoyo "$DATA/admins.json"; chmod 600 "$DATA/admins.json"
}
backup() {
  mkdir -p "$HOME_DIR/backups"; chmod 700 "$HOME_DIR/backups"
  local to; to="$HOME_DIR/backups/totoyo-$(date +%Y%m%d-%H%M%S).tar.gz"
  # game.db only grows at its end, so a copy of a running server is good.
  tar -C "$HOME_DIR" --exclude=data/published --exclude=data/shipped --exclude=data/content --warning=no-file-changed -czf "$to" data || [ $? = 1 ]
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

case "${1:-}" in
  "") sed -n '2,8p' "$0" | sed 's/^# \{0,1\}//'; exit 1;;
  password) ask_admin; exit 0;;
  backup) backup; exit 0;;
  remove)
    systemctl disable --now totoyo.service totoyo-backup.timer 2>/dev/null || true
    rm -f "$UNIT" /etc/systemd/system/totoyo-backup.{service,timer} /etc/nginx/sites-enabled/totoyo /etc/caddy/totoyo.caddy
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
if [ "$DOMAIN" = auto ]; then
  apt-get install -y -q curl ca-certificates >/dev/null
  IP="$(curl -4 -fsS --max-time 10 https://api.ipify.org || true)"
  [[ "$IP" =~ ^[0-9]+\.[0-9]+\.[0-9]+\.[0-9]+$ ]] || die "Could not find the address of this VPS."
  DOMAIN="${IP//./-}.sslip.io"
fi
[[ "$DOMAIN" =~ ^[A-Za-z0-9]([A-Za-z0-9-]*[A-Za-z0-9])?(\.[A-Za-z0-9-]+)+$ ]] || die "This is no domain: $DOMAIN"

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
  certbot --nginx -d "$DOMAIN" --non-interactive --agree-tos --register-unsafely-without-email --redirect ||
    die "No certificate. Does $DOMAIN point to this VPS? Correct it and run this script again."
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

say "5/6  Admin"
if [ -s "$DATA/admins.json" ]; then echo "There is an admin already. New password:  bash $HOME_DIR/install.sh password"; else ask_admin; fi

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
cat <<EOF
Admin page:   https://$DOMAIN/admin
In Termux, tell the game about this server (no new app is needed later if the address changes):
              bash ~/storage/downloads/push-totoyo.sh server $DOMAIN
Look inside:  journalctl -u totoyo -f
Backups:      $HOME_DIR/backups, every night, the last 14
EOF
