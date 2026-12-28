# ESP32-S3 Zero WorkFlow — Deep Dive Guide

This document provides a comprehensive technical breakdown of how the WorkFlow engine and the visual editor operate fundamentally.

---

## 🏗 System Architecture

The project consists of three interconnected layers:
1. **Frontend (plain JS in `web_ui.h`)**: Runs in the browser, manages the visual representation of nodes and connections.
2. **Web Server (`web_server.h`)**: The bridge that handles HTTP API requests and WebSocket events.
3. **Flow Engine (`engine.h`)**: The core C++ logic that parses JSON flow definitions and executes them node-by-node.

---

## ⚙ The Execution Engine

The engine is built around the `startFlowFromNodes` function, which treats a flow as a task queue.

### 1. Execution Lifecycle
When a flow is triggered (Manual, Schedule, or Webhook):
1. **Context Initialization**: A new context (cJSON object in RAM) is created. This stores the results of each node.
2. **Triggering**: Entry point node IDs are added to an execution queue.
3. **The Loop**: The engine pulls the first node ID from the queue.
4. **Variable Injection**: Before a node runs, the engine scans its config. If it finds `{{nodeId.property}}`, it looks the value up in the context.
5. **Execution**: The node performs its specific logic (e.g., HTTP GET).
6. **Result Storage**: The node's output is written to the context under its node ID.
7. **Branching**: The engine checks the node's output port status (usually `out`, but can be `true`/`false` or `body`/`done`) and adds connected nodes to the queue.
8. **Finalization**: When the queue is empty, the `finished` event is sent to the editor.

### 2. Variable Resolution Logic
The `resolveVariables` function supports nested paths and basic types.
- **Strings**: `{{node_1.data}}`
- **Numbers**: `{{node_1.status}}`
- **JSON Fields**: `{{http_1.json.users.0.name}}`
- **Nested**: `{{read_table_1.data.{{loop_1.index}}.name}}`, the inner variable is replaced first.
- **Safety**: Inserted values are never expanded again, so text from a webhook cannot read other variables.
- **Numbers** are inserted unchanged: `200`, `55.7558`.
- **JSON**: Inside quotes in a JSON body (HTTP node) or in Write Table data, quotes and line breaks of the value are escaped.

---

## 📡 Events & Logging Reference

The system provides detailed feedback through the console in the editor.

### Engine Logs (Broadcast via WebSocket)
| Log String | Event Origin |
| :--- | :--- |
| `* Run: [Name] ([N] )` | A flow starts with N entry points. |
| `> [nodeId] [[type]]` | A specific node has started its work. |
| `> Node [ID] ->[N]` | The node finished and triggered N next nodes. |
| `. Node [ID] .` | Flow branch reaches a dead end. |
| `= [Name] done` | Flow finished. |
| `! Stopped` | User clicked the Stop button. |
| `<< Webhook: [Name]` | A webhook was accepted. |
| `VLGR tunnel: [host]` | The tunnel is connected under this address. |
| `! ...` | Something went wrong, the text says what. |

### Node-Specific Logs
- **HTTP**: `[Method]: [URL]` followed by `~ HTTP:[Code]`. A negative code means that the server could not be reached.
- **Delay**: `~ Wait:[ms]ms...`.
- **Condition**: `? Condition: '[v1]' [op] '[v2]' -> [TRUE/FALSE]`.
- **Telegram**: `@ TG: [method]...` then `@ TG:[code]`.
- **Transform**: `f Script`.
- **Loop**: `L L[ID]: [Current]/[Total]`.
- **Read Table**: `{R:[path]` then `{ [rows]`.
- **Write Table**: `} W:[Name] [[Mode]]`.
- **Loop Array**: `A A[ID]: [Current]/[Total]`.
- **Break Loop**: `X X:[ID]`.

### Editor Interaction Logs (Local JS)
- `Flow [Name] saved.`: JSON sent to ESP32 Flash.
- `Duplicated [ID] to [NewID]`: Node cloned locally (not saved yet).
- `Updated config for [ID]`: Modal "Apply Changes" clicked (Note: This **does not** auto-save to flash).
- `Opening flow: [Name]`: Fetching JSON from `/flows/[Name].json`.

## 🛠 Detailed Node Mechanics

### 1. Read Table (⇱)
- **Filesystem**: Accesses `/tables/[name].json`.
- **Logic**: Parses the file as a JSON array. If the file is missing or invalid, an empty array is returned. The file itself is not changed.
- **Context Output**:
  - `data`: The raw JSON array content.
  - `count`: Integer number of items in the array.

### 2. Write Table (⇲)
- **Modes**:
  - `Append`: Reads existing array, adds new item, and writes back.
  - `Overwrite`: Creates a new array containing only the new item.
- **Variable Support**: The data to be written is processed via `resolveVariables`, allowing you to save results from previous nodes (e.g., `{"temp": {{sensor_1.json.temp}}, "time": {{start_1.last_run}}}`, where `last_run` is the Unix time of this run).
- **Safety**: If the existing table cannot be read, or the flash is full, the row is skipped with a message in the log and the old data stays.

### 3. Loop Array (⊟)
- **Input**: Expects a valid JSON array or a variable pointing to one (e.g., `{{read_table_1.data}}`).
- **Iteration**: Works similarly to the standard Loop node but extracts a specific item for each pass.
- **Context Output**:
  - `cur_data`: The current JSON object/value from the array.
  - `index`: The current iteration number (starts from 1 during body execution).
- **Branches**: Exits through `body` until the end of the array, then exits through `done`.

### 4. Break Loop (⎋)
- **Scope**: Targets the selected loop, or the **innermost active loop** if none is selected.
- **Mechanism**: The engine tracks the `activeLoopId` through the execution queue.
- **Control Flow**: Immediately pushes the target loop's `done` connections onto the execution queue and terminates the current branch. If the node is executed outside of that loop, it is safely ignored. An inner loop starts from zero again on the next pass of the outer one.

---

## 💾 Persistence Mechanics

### When is data saved to Flash (LittleFS)?
Data is not always saved immediately to prevent excessive flash wear.
- **Save (🖫)** button in the sidebar.
- **Run (▶)** saves unsaved changes first, because the device runs the saved version.
- The **ON/OFF** switch and deleting a flow take effect at once.
- **Everything else**, including "Apply Changes", moving nodes and cloning, only changes the page. The browser warns you before unsaved changes are lost.
- The engine never writes flow files. It stores the last start of periods of 10 minutes or more in `/state.json`.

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
2. The ESP32 VLGR client decodes the request and passes it to `triggerWebhook()`, the same function that serves webhooks from the local network. The editor and API are not reachable this way.
3. `triggerWebhook()` matches the path to an enabled webhook in the pre-built cache.
4. `executeWebhook()` queues the request, up to 20 of them. If the queue is full, the caller gets `503`.
5. `webhookWorkerTask` runs the queued flows one after another.
6. The body is auto-parsed and stored in `{{webhook_id.json}}` or `{{webhook_id.body}}`.
7. The flow executes exactly from that webhook node.

---

## ⚡ Performance & Limits
- **Max Operations**: A run is stopped with a message in the log after 10000 node executions, or when more than 200 nodes are waiting (prevents infinite loops).
- **Schedules**: A flow does not start again while its previous scheduled run is still active.
- **JSON depth**: JSON nested deeper than 30 levels is rejected.
- **RAM**: Large JSON responses (>10KB) can cause memory issues. It is recommended to use `Transform` nodes to filter data.
- **Parallelism**: While multiple connections can exit a node, the ESP32 executes them **sequentially** in the order they were created.
