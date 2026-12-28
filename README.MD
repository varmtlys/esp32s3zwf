# ESP32-S3 Zero WorkFlow

**ESP32-S3 Zero WorkFlow** -- a powerful and lightweight workflow automation platform inspired by n8n, but optimized to run directly on ESP32-S3 microcontrollers. It allows you to create, edit, and execute complex automation scenarios (flows) directly on the device through a user-friendly visual web interface.

## Key Features

- **Visual Flow Editor**: Build scenarios by dragging and dropping nodes. Features **Colored Ports** (Yellow for input, Green for output), **Port Reversal** for complex layouts, and **Node Cloning**.
- **Execution Engine**: High-performance execution engine with support for logic branching and loops.
- **Webhook Tunneling**: Built-in VLGR client receives webhooks from the internet through an external VLGR relay server. Only `/webhook/` addresses are reachable that way, never the editor.
- **Password and Updates**: Optional password for the editor and API, firmware updates from the browser.
- **Scheduler**: Execute flows by intervals or Cron expressions (lists, ranges, steps) in your time zone.
- **Dynamic Variables**: Pass data between nodes using the `{{nodeId.path}}` syntax.
- **Real-time Monitoring**: Monitor execution logs, heap, CPU, and Wi-Fi state. Includes real-time loading indicators for all backend fetches.

## Supported Nodes

1. **Start**: Entry point. Supports manual triggers, schedules (Period/Cron), or Webhooks.
2. **HTTP Request**: Perform GET, POST, PUT, DELETE requests to external APIs.
3. **Telegram**: Send notifications and photos via Telegram Bot API.
4. **Condition (If)**: Split the flow into `true`/`false` branches.
5. **Delay**: Pause flow execution.
6. **Transform**: Scripted data processing and arithmetic.
7. **Loop**: Repeat a section of the flow N times.
8. **Read Table**: Read JSON data from local storage.
9. **Write Table**: Save or append data to local JSON tables.
10. **Loop Array**: Iterate over data arrays (e.g., from a table).
11. **Break Loop**: Exit a loop prematurely.

## Tech Stack

- **Framework**: Arduino Framework (C++)
- **Storage**: LittleFS (stores flows, tables, and configs)
- **Networking**: Wi-Fi (ST & AP modes), WebServer, WebSockets
- **Data Engine**: cJSON for high-performance JSON manipulation
- **Tunnel**: VLGR WebSocket client (github.com/varmtlys/vlgr)

## Quick Start

1. Download `esp32s3zwf-<version>-full.bin` from [Releases](https://github.com/varmtlys/esp32s3zwf/releases) and flash it: `esptool --chip esp32s3 write_flash 0x0 esp32s3zwf-<version>-full.bin`. This erases the device. To build it yourself see [Building](#building).
2. On first boot, the device creates an access point: `ESP32-WorkFlow-Config` (password: `12345678`).
3. Connect and navigate to `http://192.168.4.1` to configure your Wi-Fi credentials.
4. Once connected, open the device's IP in your browser to access the Flow Editor.
5. Open **Settings**: set a password (without one, anyone on your network can read bot tokens and change flows) and your time zone.

Later versions are installed from **Settings → Firmware** with `esp32s3zwf-<version>.bin`; flows and settings are kept. Moving from v1.0.0-rc1 needs the full image, because the flash layout changed.

## Project Structure

- `esp32n8n.ino` -- main loop and system initialization.
- `web_ui.h` -- embedded HTML/JS/CSS for the visual editor.
- `engine.h` -- core workflow execution logic.
- `web_server.h` -- API endpoints for device management.
- `vlgr_client.h` -- VLGR WebSocket tunnel client for webhook relay.
- `config.h` -- global settings and constants.
- `test_runner.h` -- self-tests over the serial port (send `test`).
- `partitions.csv` -- flash layout: two 1.5 MB firmware slots and 896 KB for files.
- `test/` -- unit tests that run the engine on a PC.

## Building

Arduino IDE or arduino-cli, ESP32 core **3.3.x** (4.x refuses HTTPS without a CA certificate, which breaks the HTTP and Telegram nodes) and the `WebSockets` library by Markus Sattler 2.7.2. cJSON comes with the core.

```bash
arduino-cli compile --fqbn "esp32:esp32:esp32s3:CDCOnBoot=cdc,PSRAM=enabled,PartitionScheme=custom" --build-property upload.maximum_size=1572864 esp32n8n
```

Unit tests: `pio test -e native_test` (on Windows `.\pio_test.ps1`).

## External Server Setup

For webhook tunneling, deploy a [VLGR server](https://github.com/varmtlys/vlgr) on a public VPS:

```bash
git clone https://github.com/varmtlys/vlgr
cd vlgr
go build -o vlgr-server ./cmd/server
./vlgr-server -addr :4443 -http :8080 -domain your-domain.com -token YOUR_SECRET
```

See [CONFIG.MD](CONFIG.MD) for complete setup instructions including Caddy + Cloudflare.

## Further Information

- [Documentation: Nodes](NODES.MD)
- [Documentation: Execution & Editor Guide](FLOW.MD)
- [Documentation: Configuration](CONFIG.MD)

## Contributing

Have ideas for new nodes or UI improvements? Pull requests are welcome!
