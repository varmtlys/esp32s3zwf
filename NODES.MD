# ESP32-S3 Zero WorkFlow Nodes Documentation

This document describes the mechanics and configuration of each supported node type.

---

## 🏗 Common Mechanisms

### Dynamic Variables
Almost all configuration fields support dynamic variables using the syntax `{{node_id.path}}`.
- **node_id**: The unique ID of the node (e.g., `http_1`).
- **path**: The path to the data in the node's context.

**Examples**:
- `{{http_1.status}}` — Get the HTTP response code from `http_1`.
- `{{webhook_1.json.temp}}` — Get the `temp` field from the JSON body of an incoming webhook.
- `{{transform_1.result}}` — Get a calculated value from a transform node.

---

## 🏗 Editor Interface

To improve flow navigation, the editor provides the following interface features:

- **Colored Ports**: Input ports are always **Yellow** (left-aligned by default), and Output ports are always **Green** (right-aligned).
- **Port Reversal (⇆)**: Click the reversal icon in the top-right corner of a node to swap inputs to the right and outputs to the left.
- **Node Cloning (⧉)**: Quickly duplicate non-trigger nodes with their current settings.
- **Loading Indicators**: Real-time feedback in the top bar and tables list during data fetches.

---

## ◈ Start Node (Trigger)
The flow entry point. Each flow can have one start node.

### Modes:
- **Manual**: Triggered manually via the "Run" button in the Web UI.
- **Schedule**: Automatic execution at specific times.
  - **Type: Period**: Runs every X seconds.
    - `Interval`: Time in seconds.
    - `Immediate`: If true, runs as soon as the device boots/activates.
    - `Anchor`: `start` (interval from flow start) or `end` (interval from flow finish).
  - **Type: Cron**: Runs according to a 5-field Cron expression (minute hour day month weekday). Supports `*`, numbers, lists (`0,30`), ranges (`1-5`) and steps (`*/5`, `0-30/10`); Sunday is `0` or `7`. Names (`MON`, `JAN`) are not supported. If both day and weekday are set, either match is enough, as in standard cron. The time zone is set in **Settings** (default UTC). Example: `0 8 * * 1-5` (weekdays at 08:00).
  - A run is skipped while the previous scheduled run of the same flow is still active.
- **Webhook**: Waits for an external HTTP request.
  - **Path**: Custom relative path (e.g., `my/trigger`). URL becomes `https://yourdomain.com/webhook/my/trigger`.
  - If the path is empty, the node ID is used: `/webhook/start_abc12`.
  - The body is available as `{{start_id.body}}` and, if it is valid JSON, `{{start_id.json.field}}`.

Schedules and webhooks work only while the flow is switched **ON** in the flow list.

### Output Context:
- `last_run`: Unix time of this run.

---

## ⇄ HTTP Request
Performs an outgoing HTTP request to any external API.

### Configuration:
- **URL**: Web address (supports variables).
- **Method**: `GET`, `POST`, `PUT`, `PATCH`, `DELETE`.
- **Headers**: Key: Value pairs, one per line.
- **Body**: Payload for POST/PUT requests (string or JSON). In a JSON body, put text variables in quotes: `{"text": "{{webhook_1.body}}"}`; special characters are escaped for you.

### Output Context:
- `status`: HTTP response code (e.g., `200`).
- `data`: Raw response body as a string.
- `json`: Parsed JSON object (if response is valid JSON); `data` is not set in this case. A response longer than 5000 characters is cut and stays in `data` as text.

HTTPS certificates are not verified.

---

## ✉ Telegram
Sends notifications using the Telegram Bot API.

### Configuration:
- **Token**: Your BotFather API token.
- **Chat ID**: Target chat/user ID.
- **Method**:
  - `sendMessage`: Send text.
  - `sendPhoto`: Send an image from a URL.
- **Text/URL/Caption**: Content based on the selected method.

---

## ⎇ Condition (If)
Splits the flow into two branches based on a logical comparison.

### Configuration:
- **Value 1** & **Value 2**: Operands for comparison (usually variables).
- **Operator**: `==` (equal), `!=` (not equal), `>` (greater), `<` (less), `>=` (greater/equal), `<=` (less/equal), `contains` (substring match), `n-contains` (no substring), `empty` (blank/whitespace), `n-empty` (not blank).

### Branches:
- **True (1)**: Executed if the condition is met.
- **False (0)**: Executed if the condition is not met.

---

## ⏱ Delay
Pauses the execution of the current flow branch.

### Configuration:
- **MS**: Delay time in milliseconds (1000ms = 1s).

---

## ƒ Transform
Allows basic data manipulation and calculations using a simple script engine.

### Script Syntax:
`SET variable_name = expression`

**Example**:
```text
SET total_temp = {{sensor_1.json.t1}} + {{sensor_1.json.t2}}
SET average = {{transform_1.total_temp}} / 2
SET label = "2026-12-27"
```

**Supported Operations**: `+`, `-`, `*`, `/`, parentheses. `transform_1` here is the ID of this Transform node: results of earlier lines are read the same way as from any other node.

An expression that is not valid arithmetic is stored as text. Quotes always mean text. Values inserted from variables are never calculated on their own: a date like `2026-12-27` stays a date.

---

## ⟳ Loop
Repeats a section of the flow for a specified number of times.

### Configuration:
- **Count**: Number of iterations.

### Branches:
- **Done (🞪)**: (Top Port) Triggered once the loop is finished.
- **Body (⟳)**: (Bottom Port) Triggered on each iteration.

### Output Context:
- `index`: Current iteration number (starts from 1).

---

## ⇱ Read Table
Reads JSON data from a local table stored in LittleFS.

### Configuration:
- **Table**: The name of the table to read (e.g., `logs`).

### Output Context:
- `data`: An array containing all rows from the table.
- `count`: Total number of rows found.

---

## ⇲ Write Table
Appends or overwrites data in a local JSON table.

### Configuration:
- **Table**: The name of the table to write to (e.g., `history`).
- **Mode**: Either "Append" (add new row) or "Overwrite" (replace all data).
- **Data**: The JSON object to write. Supports variables inside the JSON: numbers and objects without quotes, text in quotes (e.g. `{"val": {{node_1.value}}, "name": "{{node_1.name}}"}`).

---

## ⊟ Loop Array
Iterates over each item in a data array (usually retrieved from a "Read Table" node).

### Configuration:
- **Array Variable**: The path to an array (e.g., `{{read_table_1.data}}`).

### Branches:
- **Done (🞪)**: (Top Port) Triggered after all items have been processed.
- **Body (⟳)**: (Bottom Port) Triggered for every item in the array.

### Output Context:
- `cur_data`: The current element of the array.
- `index`: Current index (starts from 0, incremented to 1 on first iteration).

---

## ⎋ Break Loop
Immediately terminates the current active loop (the innermost loop the node is placed in) and continues execution from that loop's "Done" port.

### Configuration:
- **loop_id**: Optionally specify the target loop node ID. If empty, automatically targets the innermost active loop.
