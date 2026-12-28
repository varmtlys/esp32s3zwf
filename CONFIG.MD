# ESP32-S3 Zero WorkFlow Configuration Guide

This guide provides detailed instructions on how to configure your device and set up an external server for receiving webhooks.

---

## Wi-Fi Configuration

When the device starts and cannot join the saved network within 10 seconds, it enters **Access Point (AP) Mode**. While nobody is connected to this access point, it retries the saved network every 30 seconds and switches back once it succeeds.

- **SSID**: `ESP32-WorkFlow-Config`
- **Password**: `12345678`
- **Default IP**: `192.168.4.1`

Once connected, you can configure the settings in `wifi.json`:
- `ssid`: Your Wi-Fi network name.
- `pass`: Your Wi-Fi password.

The device will automatically restart after saving these settings to connect to your network.

---

## Password, Time Zone and Firmware

All three are in the **Settings** panel.

- **Password**: protects the editor and the whole API (user name `admin`, 8 to 64 characters). Webhooks stay open so that external services can call them. Without a password, anyone on your network can change flows and read the tokens stored in them. The connection is plain HTTP, so use a password that you do not use elsewhere.
- **Forgotten password**: connect over USB, open the serial port at 115200 baud and send `reset-pass`.
- **Time zone**: used by Cron schedules, in POSIX format (for example `CET-1CEST,M3.5.0,M10.5.0/3`). Pick one from the list. Default is UTC.
- **Firmware**: upload `esp32s3zwf-<version>.bin` (not the `-full` file). Flows and settings are kept.

---

## Tunneling Configuration (VLGR)

Tunneling allows your ESP32-S3 to receive webhooks from the internet even if it is behind NAT or a firewall (no public IP required).

The ESP32 uses a **VLGR WebSocket client** to connect to a VLGR relay server deployed on a public VPS. VLGR is a free, open-source ngrok alternative written in Go.

### `tunnel.json` Parameters:
- `enabled`: `true`/`false` — Enable or disable the tunnel client.
- `host`: The domain or public IP of your VLGR server.
- `port`: The port the VLGR server listens on for WebSocket connections (default: `443` for wss://).
- `protocol`: `wss` (WebSocket over TLS, recommended) or `ws` (plain WebSocket).
- `token`: The `-token` of your VLGR server.
- `subdomain`: The name to request, for example `my-esp`. If empty, the server picks a random one on every connection, so the webhook address changes.

### Limits
- Only `/webhook/` addresses are reachable through the tunnel. Anything else gets a 404 on the device itself.
- A request must fit into 15 KB including headers. A bigger one breaks the connection, which is restored in about 5 seconds.
- The server certificate is not verified.

---

## External Server Setup (VLGR + Caddy + Cloudflare)

### Step 1: Deploy VLGR Server

On your Linux VPS (Ubuntu/Debian):

```bash
git clone https://github.com/varmtlys/vlgr
cd vlgr
go mod tidy
go build -o vlgr-server ./cmd/server
```

Create a systemd service `/etc/systemd/system/vlgr.service`:

```ini
[Unit]
Description=VLGR Tunnel Server
After=network.target

[Service]
Type=simple
ExecStart=/opt/vlgr/vlgr-server -addr 127.0.0.1:4443 -http 127.0.0.1:8080 -domain tunnel.your-domain.com -token YOUR_SECRET
Restart=always
RestartSec=3

[Install]
WantedBy=multi-user.target
```

Enable and start:
```bash
sudo systemctl enable --now vlgr
```

### Step 2: Configure Caddy

Caddy provides automatic HTTPS for the VLGR server's HTTP endpoint and wildcard TLS for tunnel subdomains.

Install Caddy with Cloudflare DNS plugin:
```bash
sudo apt install -y debian-keyring debian-archive-keyring apt-transport-https
curl -1sLf 'https://dl.cloudsmith.io/public/caddy/stable/gpg.key' | sudo gpg --dearmor -o /usr/share/keyrings/caddy-stable-archive-keyring.gpg
curl -1sLf 'https://dl.cloudsmith.io/public/caddy/stable/debian.deb.txt' | sudo tee /etc/apt/sources.list.d/caddy-stable.list
sudo apt update
sudo apt install caddy
```

Create `/etc/caddy/Caddyfile`:

```caddy
# Tunnel subdomains — wildcard TLS
*.tunnel.your-domain.com {
    tls {
        dns cloudflare {env.CF_API_TOKEN}
    }
    reverse_proxy localhost:8080
}

# VLGR WebSocket endpoint
tunnel.your-domain.com {
    reverse_proxy localhost:4443
}
```

Set Cloudflare API token:
```bash
export CF_API_TOKEN="your-cloudflare-api-token"
sudo systemctl restart caddy
```

### Step 3: Configure ESP32

In the web UI, open **VLGR Tunnel** panel:
- Enable the tunnel
- Protocol: `wss://` (secure WebSocket)
- Host: `tunnel.your-domain.com`
- Port: `443`
- Token: the one from the service file
- Subdomain: any free name, for example `my-esp`
- Click **Save & Apply**

### How it works:
1. **ESP32** opens a WebSocket connection to `wss://tunnel.your-domain.com:443`
2. Caddy terminates TLS and forwards to VLGR server on `localhost:4443`
3. The device sends the token and asks for its subdomain (e.g., `my-esp.tunnel.your-domain.com`)
4. External HTTP requests to the subdomain are proxied through the WebSocket to ESP32
5. ESP32 matches the path to an enabled webhook, queues the flow and returns `200 OK`

---

## File System Structure (LittleFS)

All data is stored in the internal flash memory:
- `/flows/` — Contains all your workflow scenarios in `.json` format.
- `/tables/` — JSON files used for simple data storage (local database).
- `/wifi.json`, `/tunnel.json`, `/settings.json` — System configuration files.
- `/state.json` — Last start of schedules with a period of 10 minutes or more.

> [!WARNING]
> Flashing the `-full.bin` image deletes all your flows, tables and settings. To back up a flow, open `http://<device-ip>/api/flow?name=<flow>` and save the page. Updating through **Settings** keeps everything.
