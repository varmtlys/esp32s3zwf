# ESP32-S3 Zero WorkFlow — Deep Dive Guide

This document provides a comprehensive technical breakdown of how the WorkFlow engine and the visual editor operate fundamentally.

---

## 🏗 System Architecture

The project consists of three interconnected layers:
1. **Frontend (Vue/JS-like in `web_ui.h`)**: Runs in the browser, manages the visual representation of nodes and connections.
2. **Web Server (`web_server.h`)**: The bridge that handles HTTP API requests and WebSocket events.
3. **Flow Engine (`engine.h`)**: The core C++ logic that parses JSON flow definitions and executes them node-by-node.

---

## ⚙ The Execution Engine

The engine is built around the `startFlowFromNodes` function, which treats a flow as a task queue.

### 1. Execution Lifecycle
When a flow is triggered (Manual, Schedule, or Webhook):
1. **Context Initialization**: A new `contextDoc` (cJSON object in RAM) is created. This stores the results of each node.
2. **Triggering**: Entry point node IDs are added to an execution queue.
3. **The Loop**: The engine pulls the first node ID from the queue.
4. **Variable Injection**: Before a node runs, the engine scans its config. If it finds `{{nodeId.property}}`, it performs a recursive lookup in the `contextDoc`.
5. **Execution**: The node performs its specific logic (e.g., HTTP GET).
6. **Result Storage**: The node's output is written to `contextDoc[nodeId]`.
7. **Branching**: The engine checks the node's output port status (usually `out`, but can be `true`/`false` or `body`/`done`) and adds connected nodes to the queue.
8. **Finalization**: When the queue is empty, the flow status is set to `finished`.

### 2. Variable Resolution Logic
The `resolveVariables` function supports nested paths and basic types.
- **Strings**: `{{node_1.data}}`
- **Numbers**: `{{node_1.status}}`
- **JSON Fields**: `{{http_1.json.users.0.name}}`
- **Safety**: Up to 10 passes of resolution are performed to allow nested variables.

---

## 📡 Events & Logging Reference

The system provides detailed feedback through the console in the editor.

### Engine Logs (Broadcast via WebSocket)
| Log String | Event Origin |
| :--- | :--- |
| `⚙ Engine: Starting execution for [Name] ([N] entry points)` | Flow trigger detected. |
| `► Executing: [nodeId] [[type]]` | A specific node has started its work. |
| `➔ Node [ID] finished, triggered [N] next nodes.` | Successful branch transition. |
| `⏹ Node [ID] finished, no further connections.` | Flow branch reaches a dead end. |
| `🗹 Engine: Flow [Name] execution FINISHED.` | Global flow completion. |
| `⚠ Engine: Execution STOPPED by user flag.` | User clicked the Stop button. |

### Node-Specific Logs
- **HTTP**: `⇄ HTTP Request to: [URL]` followed by `⇄ HTTP Response Code: [Code]`.
- **Delay**: `⏱ Delaying [ms]ms...`.
- **Condition**: `⎇ Condition: '[v1]' [op] '[v2]' -> [TRUE/FALSE]`.
- **Telegram**: `✉ Telegram: Sending [method]...` then `✉ Telegram Response: [code]`.
- **Transform**: `ƒ Running script...`.
- **Loop**: `⟳ Loop [ID]: [Current]/[Total]`.
- **Read Table**: `⇱ Read Table: [Name]`.
- **Write Table**: `⇲ Write Table: [Name] [[Mode]]`.
- **Loop Array**: `⊟ Loop Array [ID]: [Current]/[Total]`.
- **Break Loop**: `⎋ Breaking loop: [ID]`.

### Editor Interaction Logs (Local JS)
- `Flow [Name] saved.`: JSON sent to ESP32 Flash.
- `Duplicated [ID] to [NewID]`: Node cloned locally and flow auto-saved.
- `Updated config for [ID]`: Modal "Apply Changes" clicked (Note: This **does not** auto-save to flash).
- `Opening flow: [Name]`: Fetching JSON from `/flows/[Name].json`.

## 🛠 Detailed Node Mechanics

### 1. Read Table (⇱)
- **Filesystem**: Accesses `/tables/[name].json`.
- **Logic**: Parses the file as a JSON array. If the file is missing or invalid, an empty array is created.
- **Context Output**:
  - `data`: The raw JSON array content.
  - `count`: Integer number of items in the array.

### 2. Write Table (⇲)
- **Modes**:
  - `Append`: Reads existing array, adds new item, and writes back.
  - `Overwrite`: Creates a new array containing only the new item.
- **Variable Support**: The data to be written is processed via `resolveVariables`, allowing you to save results from previous nodes (e.g., `{"temp": {{sensor_1.temp}}, "time": {{start_1.last_run}}}`).

### 3. Loop Array (⊟)
- **Input**: Expects a valid JSON array or a variable pointing to one (e.g., `{{read_table_1.data}}`).
- **Iteration**: Works similarly to the standard Loop node but extracts a specific item for each pass.
- **Context Output**:
  - `cur_data`: The current JSON object/value from the array.
  - `index`: The current iteration number (starts from 1 during body execution).
- **Branches**: Exits through `body` until the end of the array, then exits through `done`.

### 4. Break Loop (⎋)
- **Scope**: Automatically targets the **innermost active loop** in the current execution branch.
- **Mechanism**: The engine tracks the `activeLoopId` through the execution queue.
- **Control Flow**: Immediately pushes the target loop's `done` connections onto the execution queue and terminates the current branch. If the node is executed outside of any loop, it is safely ignored.

---

## 💾 Persistence Mechanics

### When is data saved to Flash (LittleFS)?
Data is not always saved immediately to prevent excessive flash wear.
- **Manual Save**: When you click the **💾 (Save)** button in the sidebar.
- **Automatic Save**:
  - After duplicating a node (⧉).
  - After reversing ports (⇆).
  - After deleting a flow.
  - After a flow completes (to update `last_run` / `last_finished` timestamps).
- **Manual "Apply Changes" in config**: **Important!** This only updates the browser state. You must click the Save button afterwards to persist changes.

### JSON Structure (`/flows/name.json`)
```json
{
  "nodes": [
    { "id": "start_1", "type": "start", "x": 100, "y": 100, "config": { "mode": "manual" }, "reversed": false }
  ],
  "connections": [
    { "from": "start_1", "fromPort": "out", "to": "http_1" }
  ],
  "pan": { "x": 0, "y": 0 }
}
```

---

## 🖊 Advanced Editor Techniques

### 1. Port Coloring
Visual cues for faster wiring:
- <span style="color:#f1e05a">●</span> **Yellow (Input)**: Always accepts triggers.
- <span style="color:#2ea043">●</span> **Green (Output)**: Always sends triggers.

### 2. Node Reversal (⇆)
This feature is more than just visual. It modifies how `drawLine` calculates Bezier control points.
- **Normal**: Line exits Right (+cp) -> enters Left (-cp).
- **Reversed**: Line exits Left (-cp) -> enters Right (+cp).
The **Delete Connection (×)** button uses the cubic Bezier midpoint formula to stay glued to the curve.

### 3. Webhook Triggering (VLGR Tunnel)
When a Webhook is received via the VLGR tunnel:
1. VLGR server receives the HTTP request, serializes it, and sends it over WebSocket.
2. The ESP32 VLGR client deserializes the request and forwards it to localhost:80.
3. The HTTP server matches the URL to a webhook endpoint via the pre-built cache.
4. `executeWebhook()` queues the request for background processing.
5. `webhookWorkerTask` dequeues and spawns a flow execution task.
6. The body is auto-parsed and stored in `{{webhook_id.json}}` or `{{webhook_id.body}}`.
7. The flow executes exactly from that webhook node.

---

## ⚡ Performance & Limits
- **Max Operations**: Safety counter stops execution after 1000 node transitions (prevents infinite loops).
- **RAM**: Large JSON responses (>10KB) can cause memory issues. It is recommended to use `Transform` nodes to filter data.
- **Parallelism**: While multiple connections can exit a node, the ESP32 executes them **sequentially** in the order they were created.
