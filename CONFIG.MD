# ESP32-S3 Zero WorkFlow Configuration Guide

This guide provides detailed instructions on how to configure your device and set up an external server for receiving webhooks.

---

## Wi-Fi Configuration

When the device starts and cannot find a saved network, it enters **Access Point (AP) Mode**.

- **SSID**: `ESP32-WorkFlow-Config`
- **Password**: `12345678`
- **Default IP**: `192.168.4.1`

Once connected, you can configure the settings in `wifi.json`:
- `ssid`: Your Wi-Fi network name.
- `pass`: Your Wi-Fi password.

The device will automatically restart after saving these settings to connect to your network.

---

## Tunneling Configuration (VLGR)

Tunneling allows your ESP32-S3 to receive webhooks from the internet even if it is behind NAT or a firewall (no public IP required).

The ESP32 uses a **VLGR WebSocket client** to connect to a VLGR relay server deployed on a public VPS. VLGR is a free, open-source ngrok alternative written in Go.

### `tunnel.json` Parameters:
- `enabled`: `true`/`false` — Enable or disable the tunnel client.
- `host`: The domain or public IP of your VLGR server.
- `port`: The port the VLGR server listens on for WebSocket connections (default: `443` for wss://).
- `protocol`: `wss` (WebSocket over TLS, recommended) or `ws` (plain WebSocket).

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
ExecStart=/opt/vlgr/vlgr-server -addr 127.0.0.1:4443 -http 127.0.0.1:8080 -domain tunnel.your-domain.com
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
- Click **Save & Apply**

### How it works:
1. **ESP32** opens a WebSocket connection to `wss://tunnel.your-domain.com:443`
2. Caddy terminates TLS and forwards to VLGR server on `localhost:4443`
3. VLGR server assigns a unique subdomain (e.g., `a3f8.tunnel.your-domain.com`)
4. External HTTP requests to the subdomain are proxied through the WebSocket to ESP32
5. ESP32 processes the request via its local HTTP server (port 80) and returns the response

---

## File System Structure (LittleFS)

All data is stored in the internal flash memory:
- `/flows/` — Contains all your workflow scenarios in `.json` format.
- `/tables/` — JSON files used for simple data storage (local database).
- `/wifi.json`, `/tunnel.json` — System configuration files.

> [!WARNING]
> Clearing LittleFS during flashing will delete all your flows. Always back up your `/flows` folder via the web interface.
