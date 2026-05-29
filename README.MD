# ESP32-S3 Zero WorkFlow

**ESP32-S3 Zero WorkFlow** -- a powerful and lightweight workflow automation platform inspired by n8n, but optimized to run directly on ESP32-S3 microcontrollers. It allows you to create, edit, and execute complex automation scenarios (flows) directly on the device through a user-friendly visual web interface.

## Key Features

- **Visual Flow Editor**: Build scenarios by dragging and dropping nodes. Features **Colored Ports** (Yellow for input, Green for output), **Port Reversal** for complex layouts, and **Node Cloning**.
- **Execution Engine**: High-performance execution engine with support for logic branching and loops.
- **Webhook Tunneling**: Built-in VLGR client for proxying incoming webhooks via WebSocket through an external VLGR relay server.
- **Scheduler**: Execute flows by intervals or using the powerful Cron syntax.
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
- **Storage**: LittleFS (stores flows, configs, and logs)
- **Networking**: Wi-Fi (ST & AP modes), WebServer, WebSockets
- **Data Engine**: cJSON for high-performance JSON manipulation
- **Tunnel**: VLGR WebSocket client (github.com/varmtlys/vlgr)

## Quick Start

1. Compile and upload the firmware to your ESP32-S3.
2. On first boot, the device creates an access point: `ESP32-WorkFlow-Config` (password: `12345678`).
3. Connect and navigate to `http://192.168.4.1` to configure your Wi-Fi credentials.
4. Once connected, open the device's IP in your browser to access the Flow Editor.

## Project Structure

- `esp32n8n.ino` -- main loop and system initialization.
- `web_ui.h` -- embedded HTML/JS/CSS for the visual editor.
- `engine.h` -- core workflow execution logic.
- `web_server.h` -- API endpoints for device management.
- `vlgr_client.h` -- VLGR WebSocket tunnel client for webhook relay.
- `config.h` -- global settings and constants.

## External Server Setup

For webhook tunneling, deploy a [VLGR server](https://github.com/varmtlys/vlgr) on a public VPS:

```bash
git clone https://github.com/varmtlys/vlgr
cd vlgr
go build ./cmd/server
./vlgr-server -addr :4443 -http :8080 -domain your-domain.com
```

See [CONFIG.MD](CONFIG.MD) for complete setup instructions including Caddy + Cloudflare.

## Further Information

- [Documentation: Nodes](NODES.MD)
- [Documentation: Execution & Editor Guide](FLOW.MD)
- [Documentation: Configuration](CONFIG.MD)

## Contributing

Have ideas for new nodes or UI improvements? Pull requests are welcome!
