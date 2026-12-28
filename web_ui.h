#ifndef WEB_UI_H
#define WEB_UI_H

#include <Arduino.h>

const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>ESP32 WorkFlow</title>
<style>
:root {
--bg: #0b0e14;
--panel: rgba(22, 27, 34, 0.8);
--accent: #ff6d00;
--text: #e6edf3;
--node-bg: #161b22;
--node-border: #30363d;
--trigger: #238636;
--action: #1f6feb;
--logic: #8957e5;
--table: #d2a8ff;
}
body {
margin: 0; background: var(--bg); color: var(--text);
font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Helvetica, Arial, sans-serif;
display: flex; height: 100vh; overflow: hidden;
}
.sidebar {
width: 250px; background: var(--panel); border-right: 1px solid var(--node-border);
padding: 20px; display: flex; flex-direction: column; gap: 10px; z-index: 10;
margin-top: 0; height: calc(100vh - 35px);
}
.sidebar h2 { font-size: 1.2rem; margin-top: 0; color: var(--accent); }
#canvas {
flex-grow: 1; position: relative; overflow: hidden;
background-image: radial-gradient(circle at 1px 1px, #30363d 1px, transparent 0);
background-size: 20px 20px; margin-top: 35px;
}
.node {
position: absolute; width: 160px; background: var(--node-bg);
border: 2px solid var(--node-border); border-radius: 10px;
padding: 10px; box-shadow: 0 8px 24px rgba(0,0,0,0.5);
transition: transform 0.1s, border-color 0.2s;
}
.node:hover { border-color: var(--accent); }
.node-header { display: flex; align-items: center; gap: 8px; font-weight: bold; margin-bottom: 5px; font-size: 0.85rem; }
.node-icon { width: 13px; height: 13px; border-radius: 50%; }
.node-label { font-size: 0.65rem; color: #8b949e; margin-top: 5px; text-transform: uppercase; letter-spacing: 0.05em; }
.port {
width: 10px; height: 10px; background: #8b949e; border-radius: 50%;
position: absolute; cursor: crosshair; z-index: 5;
}
.port:hover { background: var(--accent); transform: scale(1.2); }
.port.in { left: -6px; top: 14px; }
.port.out { right: -6px; top: 14px; }
.port-label { position: absolute; font-size: 0.6rem; color: #8b949e; top: -14px; left: 10px; }
svg { position: absolute; top: 0; left: 0; width: 1px; height: 1px; pointer-events: none; overflow: visible; }
path { stroke: #8b949e; stroke-width: 1.3; fill: none; opacity: 0.6; }
path.selected { stroke: var(--accent); opacity: 1; }
.config-overlay {
position: fixed; left: 50%; top: 50%; width: 350px; max-height: 85vh;
background: var(--bg); border: 1px solid var(--node-border); border-radius: 10px;
transform: translate(-50%, -50%) scale(0.9); opacity: 0; pointer-events: none;
transition: 0.2s; padding: 20px; z-index: 100; box-shadow: 0 10px 30px rgba(0,0,0,0.8);
display: flex; flex-direction: column; overflow-y: auto;
}
.config-overlay.open { transform: translate(-50%, -50%) scale(1); opacity: 1; pointer-events: all; }
label { display: block; font-size: 0.75rem; color: #8b949e; margin-bottom: 4px; }
input, select, textarea {
width: 100%; background: #0d1117; border: 1px solid var(--node-border);
color: white; padding: 8px; border-radius: 6px; margin-bottom: 12px; font-size: 0.85rem; box-sizing: border-box;
}
.actions { margin-top: auto; display: flex; flex-direction: column; gap: 8px; }
button {
padding: 10px; border-radius: 6px; border: none; cursor: pointer;
font-weight: bold; transition: 0.2s;
}
.btn-primary { background: var(--accent); color: white; }
.btn-secondary { background: #21262d; color: white; }
.btn-danger { background: #da3633; color: white; }
button:hover { filter: brightness(1.2); }
#console {
position: fixed; bottom: 0; left: 291px; right: 0; height: 100px;
background: rgba(0,0,0,0.9); border-top: 1px solid var(--node-border);
padding: 10px; font-family: monospace; font-size: 0.7rem;
overflow-y: auto; color: #7ee787; z-index: 5;
}
#warnings { position: fixed; top: 36px; left: 291px; right: 0; z-index: 9; font-size: 0.8rem; text-align: center; }
#warnings div { background: #da3633; color: white; padding: 6px; display: none; }
#warnings a { color: white; }
.node.executing {
border-color: #f1e05a !important;
box-shadow: 0 0 15px rgba(241, 224, 90, 0.5);
transform: scale(1.02);
}
.node.selected { border-color: var(--accent); outline: 2px solid var(--accent); }
.conn-del-btn {
width: 16px; height: 16px; background: #555555ff; color: white;
border-radius: 50%; font-size: 10px; line-height: 16px; text-align: center;
cursor: pointer; border: 1px solid rgba(255,255,255,0.2);
transition: 0.2s; pointer-events: all;
}
.conn-del-btn:hover { transform: scale(1.3); background: #ff7b72; }
#top-bar {
position: fixed; top: 0; left: 291px; right: 0; height: 35px;
background: #161b22; border-bottom: 1px solid var(--node-border);
display: flex; align-items: center; justify-content: flex-end; padding: 0 15px; z-index: 1001;
font-size: 0.65rem; gap: 4px;
}
.stat-group { display: flex; align-items: center; gap: 8px; border-right: 1px solid #30363d; padding: 0 8px; height: 18px; line-height: 18px; }
.stat-group:last-child { border-right: none; }
.stat-badge { background: transparent; padding: 0; color: #8b949e; display: flex; align-items: center; gap: 4px; }
.stat-badge span { color: var(--text); font-weight: 500; }
.node-grid { display: grid; grid-template-columns: repeat(4, 1fr); gap: 6px; margin-bottom: 15px; }
.sidebar-item-mini {
padding: 10px 0; background: #21262d; border-radius: 6px; cursor: pointer;
border: 1px solid transparent; font-size: 0.72rem;
display: flex; justify-content: center; align-items: center;
width: 100%; box-sizing: border-box; overflow: hidden;
}
.sidebar-item-mini:hover { border-color: var(--accent); background: #30363d; }
.sidebar-item-mini i { font-style: normal; font-size: 1.1rem; display: block; flex-shrink: 0; width: 18px; text-align: center; }
.help-box { background: rgba(255,109,0,0.1); border-left: 3px solid var(--accent); padding: 8px; font-size: 0.75rem; margin-bottom: 12px; }
.flow-mgmt-item {
display: flex; align-items: center; justify-content: space-between;
padding: 8px; background: #21262d; border-radius: 6px; margin-bottom: 5px; font-size: 0.8rem;
}
.flow-mgmt-item span { flex: 1; cursor: pointer; }
.flow-mgmt-item .toggle { cursor: pointer; color: var(--accent); font-weight: bold; }
.flow-mgmt-item .toggle.off { color: #8b949e; }
.flow-mgmt-item.active { border: 1px solid var(--accent); background: #30363d; }
.node-clone-btn {
position: absolute; bottom: 5px; right: 5px;
width: 18px; height: 18px; background: #21262d;
border-radius: 4px; cursor: pointer; color: #8b949e;
font-size: 10px; line-height: 18px; text-align: center;
border: 1px solid #30363d; z-index: 10;
}
.node-clone-btn:hover { background: var(--accent); color: white; border-color: var(--accent); }
.node-rev-btn {
position: absolute; top: 5px; right: 5px;
width: 18px; height: 18px; background: #21262d;
border-radius: 4px; cursor: pointer; color: #8b949e;
font-size: 10px; line-height: 18px; text-align: center;
border: 1px solid #30363d; z-index: 10;
}
.node-rev-btn:hover { background: var(--accent); color: white; border-color: var(--accent); }
.node.reversed .port.in { left: auto; right: -6px; }
.node.reversed .port.out { left: -6px; right: auto; }
.node.reversed .port-label { left: auto; right: 10px; }
.port.in { background: #f1e05a !important; }
.port.out { background: #2ea043 !important; }
.sidebar button { font-family: 'Segoe UI', system-ui, sans-serif; text-transform: none; letter-spacing: 0; font-size: 0.8rem; }
.copyable-url {
background: rgba(35, 134, 54, 0.1);
border: 1px dashed #238636;
color: #7ee787;
padding: 8px;
border-radius: 6px;
font-size: 0.75rem;
cursor: pointer;
word-break: break-all;
transition: 0.2s;
margin-bottom: 12px;
}
.copyable-url:active { transform: scale(0.98); }
@keyframes spin { 100% { transform:rotate(360deg); } }
.spinner {
  width: 14px; height: 14px; border: 2px solid rgba(255,255,255,0.2);
  border-top-color: var(--accent); border-radius: 50%;
  animation: spin 0.8s linear infinite; display: inline-block; vertical-align: middle;
}
</style>
</head>
<body>
<div class="sidebar">
<h2>FlowEditor</h2>
<div class="node-grid">
<div class="sidebar-item-mini" onclick="addNode('start')" title="Start Trigger"><i>◈</i></div>
<div class="sidebar-item-mini" onclick="addNode('http')" title="HTTP Request"><i>⇄</i></div>
<div class="sidebar-item-mini" onclick="addNode('condition')" title="If Condition"><i>⎇</i></div>
<div class="sidebar-item-mini" onclick="addNode('delay')" title="Delay Timer"><i>⏱</i></div>
<div class="sidebar-item-mini" onclick="addNode('transform')" title="Transform Script"><i>ƒ</i></div>
<div class="sidebar-item-mini" onclick="addNode('loop')" title="Loop Block"><i>⟳</i></div>
<div class="sidebar-item-mini" onclick="addNode('telegram')" title="Telegram Bot"><i>✉</i></div>
<div class="sidebar-item-mini" onclick="addNode('read_table')" title="Read Table" style="color:var(--table)"><i>⇱</i></div>
<div class="sidebar-item-mini" onclick="addNode('write_table')" title="Write Table" style="color:var(--table)"><i>⇲</i></div>
<div class="sidebar-item-mini" onclick="addNode('loop_array')" title="Loop Array Data" style="color:var(--table)"><i>⊟</i></div>
<div class="sidebar-item-mini" onclick="addNode('break_loop')" title="Break Loop" style="color:#e34c26"><i>⎋</i></div>
</div>
<hr style="border:0; border-top:1px solid var(--node-border); margin:10px 0">
<label style="color:var(--accent); font-weight:bold">Flow Control: <span id="current-flow-display" style="color:white"></span></label>
<div style="display:grid; grid-template-columns: repeat(4, 1fr); gap:5px; margin-top:5px">
<button class="btn-primary" style="padding:10px 0" onclick="saveFlow()" title="Save Flow">🖫</button>
<button class="btn-secondary" style="background:#238636; padding:10px 0" onclick="runFlow()" title="Run Flow">▶</button>
<button class="btn-danger" style="padding:10px 0; background:#da3633" onclick="stopFlow()" title="Stop Flow">⏹</button>
<button class="btn-danger" style="padding:10px 0" onclick="deleteCurrentFlow()" title="Delete Flow">🗑</button>
</div>
<hr style="border:0; border-top:1px solid var(--node-border); margin:10px 0">
<label style="color:var(--accent); font-weight:bold">Manage Flows</label>
<div style="display:flex; gap:5px; margin-bottom:10px">
<input id="new-flow-name" placeholder="New Flow Name" style="margin:0; font-size:0.7rem; flex:1">
<button class="btn-primary" onclick="createFlow()" style="padding:5px 10px">+</button>
</div>
<div id="flow-mgmt-list" style="overflow-y:auto; max-height:250px"></div>
<hr style="border:0; border-top:1px solid var(--node-border); margin:10px 0">
<button class="btn-secondary" onclick="openSettings()">⚙ Settings</button>
<button class="btn-secondary" style="margin-top:5px; background:#4f46e5" onclick="openWifiConfig()">🖧 WiFi</button>
<button class="btn-secondary" style="margin-top:5px" onclick="openTunnelPanel()">↩ VLGR Tunnel</button>
<button class="btn-secondary" style="margin-top:5px; background:var(--table); color:#000" onclick="openTablesPanel()">🗐 Tables</button>
</div>
<div id="top-bar">
<div id="loader" style="display:none; align-items:center; margin-right:auto; padding-left:15px; color:var(--accent); font-weight:bold; gap:8px">
  <div class="spinner"></div><span>Loading...</span>
</div>
<div class="stat-group" title="CPU and Temperature">
<div class="stat-badge" title="CPU Clock Frequency"><span id="stat-cpu">-</span>MHz</div>
<div class="stat-badge" title="ESP32 Internal Temperature"><span id="stat-temp">-</span>°C</div>
</div>
<div class="stat-group" title="WiFi Connection Details">
<div class="stat-badge" title="SSID and Signal Strength"><span id="stat-ssid">-</span> (<span id="stat-rssi">-</span>dBm)</div>
<div class="stat-badge" title="Local IP Address"><span id="stat-ip">-</span></div>
</div>
<div class="stat-group" title="Memory and Storage Status">
<div class="stat-badge" title="Free Internal SRAM"><span id="stat-heap">-</span>KB</div>
<div id="psram-badge" class="stat-badge" title="Free PSRAM" style="display:none"><span id="stat-psram">-</span>KB</div>
<div class="stat-badge" title="FS Free / Total Space"><span id="stat-fs">-/-</span>KB</div>
<div class="stat-badge" title="Total Flash Size"><span id="stat-flash">-</span>MB</div>
</div>
<div class="stat-group" title="System Stability and Info">
<div class="stat-badge" title="ESP-IDF SDK Version"><span id="stat-sdk">-</span></div>
<div class="stat-badge" title="Boot Reset Reason"><span id="stat-reset">-</span></div>
<div class="stat-badge" title="Total System Uptime"><span id="stat-uptime">-</span>s</div>
</div>
</div>
<div id="warnings">
<div id="wifi-warning">⚠ Setup mode, no Internet access. <a href="#" onclick="openWifiConfig()">Configure WiFi</a></div>
<div id="pass-warning">⚠ Anyone on this network can change flows and read their tokens. <a href="#" onclick="openSettings()">Set a password</a></div>
</div>
<div id="canvas">
<div id="canvas-inner" style="position:absolute; top:0; left:0; width:0; height:0; overflow:visible">
<svg id="svg-connections" style="overflow:visible"></svg>
</div>
</div>
<div id="console">System initialized. Ready to flow.</div>
<div id="config-panel" class="config-overlay">
<h3 id="cfg-node-title">Node Config</h3>
<div id="node-help" class="help-box"></div>
<div id="cfg-fields"></div>
<div class="actions">
<button class="btn-primary" onclick="closeConfig()">Apply Changes</button>
<button class="btn-danger" onclick="deleteNode()">Delete Node</button>
<button class="btn-secondary" onclick="document.getElementById('config-panel').classList.remove('open')">Cancel</button>
</div>
</div>
<div id="wifi-panel" class="config-overlay" style="z-index:101">
<h3>WiFi Settings</h3>
<label>SSID</label>
<input id="wifi-ssid" placeholder="Network Name">
<label>Password</label>
<input id="wifi-pass" type="password" placeholder="Leave empty to keep the current one" autocomplete="new-password">
<div class="actions">
<button class="btn-primary" onclick="saveWifi()">Save & Reboot</button>
<button class="btn-secondary" onclick="document.getElementById('wifi-panel').classList.remove('open')">Cancel</button>
</div>
</div>
<div id="settings-panel" class="config-overlay" style="z-index:101">
<h3>Settings</h3>
<label>Password (user name: admin)</label>
<input id="set-pass" type="password" placeholder="" autocomplete="new-password">
<label id="set-nopass-row"><input type="checkbox" id="set-nopass" style="width:auto"> Remove the password</label>
<label>Time zone for schedules (POSIX format)</label>
<input id="set-tz" list="tz-list" placeholder="UTC0">
<datalist id="tz-list">
<option value="UTC0">UTC</option>
<option value="GMT0BST,M3.5.0/1,M10.5.0">London</option>
<option value="CET-1CEST,M3.5.0,M10.5.0/3">Berlin, Paris, Rome</option>
<option value="EET-2EEST,M3.5.0/3,M10.5.0/4">Kyiv, Helsinki</option>
<option value="MSK-3">Moscow</option>
<option value="<+04>-4">Samara, Dubai</option>
<option value="<+05>-5">Yekaterinburg, Almaty</option>
<option value="<+06>-6">Omsk</option>
<option value="<+07>-7">Novosibirsk, Bangkok</option>
<option value="<+08>-8">Irkutsk, Singapore</option>
<option value="<+09>-9">Yakutsk</option>
<option value="<+10>-10">Vladivostok</option>
<option value="IST-5:30">India</option>
<option value="JST-9">Tokyo</option>
<option value="EST5EDT,M3.2.0,M11.1.0">New York</option>
<option value="CST6CDT,M3.2.0,M11.1.0">Chicago</option>
<option value="PST8PDT,M3.2.0,M11.1.0">Los Angeles</option>
</datalist>
<div class="actions"><button class="btn-primary" onclick="saveSettings()">Save</button></div>
<h3 style="margin-top:20px">Firmware <span id="fw-version" style="color:#8b949e"></span></h3>
<label>esp32s3zwf-vX.Y.Z.bin (not the -full one). Flows and settings are kept.</label>
<input id="ota-file" type="file" accept=".bin">
<div class="actions">
<button class="btn-secondary" id="ota-btn" onclick="uploadFirmware()">Update firmware</button>
<button class="btn-secondary" onclick="document.getElementById('settings-panel').classList.remove('open')">Close</button>
</div>
</div>

<div id="tables-panel" class="config-overlay">
<h2 style="margin-top:0">🗐 Manage Tables</h2>
<div style="display:flex; gap:5px; margin-bottom:15px">
<input id="new-table-name" placeholder="New Table Name" style="margin:0; font-size:0.8rem; flex:1">
<button class="btn-primary" onclick="createTable()" style="padding:8px">+</button>
</div>
<div id="tables-list" style="overflow-y:auto; max-height:200px; margin-bottom:15px; border:1px solid var(--node-border); border-radius:6px; padding:5px"></div>
<h3 style="font-size:0.9rem; margin-top:10px">Table Data (JSON)</h3>
<textarea id="table-data-view" rows="8" readonly style="width:100%; background:#000; color:#7ee787; font-family:monospace; margin-bottom:10px; font-size:0.75rem"></textarea>
<div class="actions">
<button class="btn-secondary" onclick="document.getElementById('tables-panel').classList.remove('open')">Close</button>
</div>
</div>

<div id="tunnel-panel" class="config-overlay" style="z-index:101; width:500px; max-height:80vh; overflow-y:auto">
<h3>VLGR Tunnel</h3>
<div class="help-box">
Makes webhooks reachable from the internet through a VLGR relay server. Only /webhook/ addresses go through, never this editor.<br>
<small>VLGR server: github.com/varmtlys/vlgr</small>
</div>
<label><input type="checkbox" id="tunnel-enabled" style="width:auto; margin-bottom:10px"> Enable VLGR Tunnel</label>
<label>Protocol</label>
<select id="tunnel-protocol">
<option value="wss">wss:// (secure WebSocket)</option>
<option value="ws">ws:// (plain WebSocket)</option>
</select>
<label>VLGR Server Host</label>
<input id="tunnel-host" placeholder="domain.com">
<label>Port (443 for wss://)</label>
<input id="tunnel-port" type="number" placeholder="443">
<label>Token</label>
<input id="tunnel-token" type="password" autocomplete="new-password">
<label>Subdomain (empty: the server picks a random one on every connection)</label>
<input id="tunnel-subdomain" placeholder="my-esp">
<label id="tunnel-state"></label>
<div class="actions">
<button class="btn-primary" onclick="saveTunnelConfig()">Save &amp; Apply</button>
<button class="btn-secondary" onclick="document.getElementById('tunnel-panel').classList.remove('open')">Cancel</button>
</div>
</div>
<script>

// navigator.clipboard needs https, which the device does not have
function copyToClipboard(t) {
const el = document.createElement('textarea');
el.value = t;
document.body.appendChild(el);
el.select();
const ok = document.execCommand('copy');
el.remove();
log(ok ? 'Copied.' : '⚠ Copying is blocked by the browser.');
}
function isAnyModalOpen() {
  return !!document.querySelector('.config-overlay.open')
}
async function fetchWithLoader(url, options = {}) {
  const loader = document.getElementById('loader');
  if(loader) loader.style.display = 'flex';
  try {
return await window.fetch(url, options);
  } finally {
if(loader) loader.style.display = 'none';
  }
}
// Sends a change to the device. Logs and shows the reason when it was refused.
async function send(url, options = { method: 'POST' }) {
  let error;
  try {
const res = await fetchWithLoader(url, options);
if (res.ok) return true;
error = await res.text() || `HTTP ${res.status}`;
  } catch(e) { error = 'device is not responding'; }
  log(`⚠ ${error}`);
  alert(error);
  return false;
}
// --- Tables Management ---
async function openTablesPanel() {
if (isAnyModalOpen()) return;
document.getElementById('tables-panel').classList.add('open');
await loadTablesList();
}
async function loadTablesList() {
document.getElementById('tables-list').innerHTML = '<div style="text-align:center; padding:15px"><div class="spinner"></div></div>';
try {
const res = await fetchWithLoader('/api/tables');
const list = await res.json();
let html = '';
list.forEach(t => {
html += `<div class="flow-mgmt-item">
<span onclick="viewTableData(${jsArg(t.name)})">🗏 ${escapeHtml(t.name)} <small>(${(t.size/1024).toFixed(1)}kb)</small></span>
<div style="display:flex; gap:5px">
<button class="btn-danger" style="padding:4px 8px; font-size:0.7rem; background:#da3633" onclick="deleteTable(${jsArg(t.name)})">Del</button>
</div></div>`;
});
document.getElementById('tables-list').innerHTML = html || '<div style="color:#8b949e; font-size:0.8rem; text-align:center">No tables</div>';
document.getElementById('table-data-view').value = '';
} catch(e) { log("Error loading tables"); }
}
async function createTable() {
const val = document.getElementById('new-table-name').value.trim();
if (!val) return;
if (!await send(`/api/table?name=${encodeURIComponent(val)}`)) return;
document.getElementById('new-table-name').value = '';
await loadTablesList();
}
async function deleteTable(name) {
 if (!confirm(`Delete table ${name}? All data will be lost.`)) return;
 await send(`/api/table?name=${encodeURIComponent(name)}`, { method: 'DELETE' });
await loadTablesList();
}
async function viewTableData(name) {
try {
const res = await fetchWithLoader(`/api/table/data?name=${encodeURIComponent(name)}`);
const data = await res.json();
document.getElementById('table-data-view').value = JSON.stringify(data, null, 2);
} catch(e) { document.getElementById('table-data-view').value = "Error reading data."; }
}
let flowList = [];
let currentFlow = "default";
let loaded = false;  // only a flow that was read completely may be saved back
let dirty = false;
let wifiData = { ssid: '' };
let nodes = [];
let connections = [];
let selectedNodeId = null;
let dragInfo = { active: false, node: null, offset: { x: 0, y: 0 } };
let connInfo = { active: false, from: null, fromPort: null };
let panX = 0, panY = 0;
let isPanning = false, startPanX = 0, startPanY = 0;
function updatePan() {
const inner = document.getElementById('canvas-inner');
if (inner) inner.style.transform = `translate(${panX}px, ${panY}px)`;
document.getElementById('canvas').style.backgroundPosition = `${panX}px ${panY}px`;
}
let dragDist = 0;
window.onmousedown = (e) => {
  if (e.target.id === 'canvas' || e.target.id === 'svg-connections' || e.target.id === 'canvas-inner') {
isPanning = true;
startPanX = e.clientX - panX;
startPanY = e.clientY - panY;
if (!document.getElementById('config-panel').classList.contains('open')) {
  document.querySelectorAll('.node').forEach(n => n.classList.remove('selected'));
  selectedNodeId = null;
}
  }
};
async function init() {
try {
const wifiStatus = await fetchWithLoader('/api/status');
const status = await wifiStatus.json();
wifiData = { ssid: status.ssid };
wsToken = status.wsToken;
document.getElementById('fw-version').innerText = status.version;
if (!status.hasPass) document.getElementById('pass-warning').style.display = 'block';
if (status.apMode) document.getElementById('wifi-warning').style.display = 'block';
await refreshFlowList();
await openFlow(currentFlow);
initWebSocket();
} catch(e) { log("⚠ The device is not responding, reload the page."); }
}
let ws, wsToken;
async function reconnect() {
// The token changes when the device restarts
try { wsToken = (await (await window.fetch('/api/status')).json()).wsToken; } catch(e) {}
initWebSocket();
}
function initWebSocket() {
ws = new WebSocket(`ws://${window.location.hostname}:81/?t=${wsToken}`);
ws.onmessage = (e) => {
try {
const data = JSON.parse(e.data);
if (data.event === 'stats') {
document.getElementById('stat-heap').innerText = (data.heap/1024).toFixed(1);
if (data.psram > 0) {
document.getElementById('psram-badge').style.display = 'flex';
document.getElementById('stat-psram').innerText = (data.psram/1024).toFixed(0);
}
document.getElementById('stat-uptime').innerText = data.uptime;
document.getElementById('stat-ip').innerText = data.ip;
document.getElementById('stat-ssid').innerText = data.ssid;
document.getElementById('stat-rssi').innerText = data.rssi;
document.getElementById('stat-cpu').innerText = data.cpu;
document.getElementById('stat-flash').innerText = data.flash;
if (data.fs_total) {
  const freeKb = ((data.fs_total - data.fs_used) / 1024).toFixed(0);
  const totalKb = (data.fs_total / 1024).toFixed(0);
  document.getElementById('stat-fs').innerText = `${freeKb}/${totalKb}`;
}
document.getElementById('stat-sdk').innerText = data.sdk;
document.getElementById('stat-reset').innerText = data.reset;
if(data.temp) document.getElementById('stat-temp').innerText = data.temp;
}
if (data.event === 'executing') {
document.querySelectorAll('.node').forEach(n => n.classList.remove('executing'));
const el = document.querySelector(`.node[data-id="${CSS.escape(data.nodeId)}"]`);
if (el) {
el.classList.add('executing');
if (data.current) {
let badge = el.querySelector('.loop-counter');
if (badge) badge.innerText = `${data.current}/${data.total}`;
}
}
}
if (data.event === 'finished' || data.event === 'stopped') {
if(data.event === 'stopped') log("⚠ Flow execution stopped by user.");
else log("🗹 Flow execution finished.");
setTimeout(() => {
document.querySelectorAll('.node').forEach(n => n.classList.remove('executing'));
document.querySelectorAll('.loop-counter').forEach(el => el.innerText = '');
}, 500);
}
if (data.event === 'tunnel') tunnel.url = data.url;
if (data.event === 'log') {
  log(data.msg);
}
} catch(err) { /* ignore malformed messages */ }
};
ws.onerror = () => {};
ws.onclose = () => setTimeout(reconnect, 2000);
}
async function refreshFlowList() {
const res = await fetchWithLoader('/api/flows');
const data = await res.json();
flowList = data;
if(!flowList.find(f => f.name === currentFlow) && flowList.length > 0 && !loaded) currentFlow = flowList[0].name;
const display = document.getElementById('current-flow-display');
if(display) display.innerText = currentFlow;
const list = document.getElementById('flow-mgmt-list');
if(list) {
list.innerHTML = flowList.map(f => {
const safe = escapeHtml(f.name);
return `
<div class="flow-mgmt-item ${f.name.trim() === currentFlow.trim() ? 'active' : ''}">
<span onclick="openFlow(${jsArg(f.name)})">${safe}</span>
<div class="toggle ${f.enabled?'':'off'}" onclick="toggleFlowEnabled(${jsArg(f.name)}, ${!f.enabled})">
${f.enabled?'ON':'OFF'}
</div>
</div>`;
}).join('');
}
}
async function toggleFlowEnabled(name, status) {
if (await send(`/api/flow/status?name=${encodeURIComponent(name)}&enabled=${status}`)) {
log(`Flow ${name} ${status ? 'enabled' : 'disabled'}`);
// Otherwise the next save from this page would switch it back
const start = nodes.find(n => n.type === 'start');
if (name === currentFlow && start) start.config.enabled = status;
}
refreshFlowList();
}
// Fills in options that older versions did not store
function normalizeNode(n) { n.config = { ...getDefaultConfig(n.type), ...n.config }; return n; }
async function openFlow(name) {
if (dirty && !confirm(`Discard unsaved changes in "${currentFlow}"?`)) return;
currentFlow = name;
nodes = []; connections = []; panX = 0; panY = 0;
loaded = false; dirty = false; selectedNodeId = null;
updatePan(); render();
log(`Opening flow: ${name}`);
refreshFlowList(); // Update UI highlighting immediately
let data;
try {
const res = await fetchWithLoader(`/api/flow?name=${encodeURIComponent(name)}`);
if (res.status === 404) data = {};
else if (!res.ok) throw new Error(`HTTP ${res.status}`);
else data = await res.json();
} catch(e) {
if (name === currentFlow) log(`⚠ Could not read flow ${name}. Open it again to retry; saving is disabled so it is not overwritten.`);
return;
}
if (name !== currentFlow) return; // another flow was opened meanwhile
nodes = (data.nodes || []).map(normalizeNode);
connections = data.connections || [];
if(data.pan) { panX = data.pan.x || 0; panY = data.pan.y || 0; }
loaded = true;
updatePan();
render();
}
async function createFlow() {
const name = document.getElementById('new-flow-name').value.trim();
if(!name) return;
if (/[\/\\]|\.\./.test(name)) return alert('A flow name cannot contain / \\ or ..');
if (flowList.some(f => f.name === name)) return alert(`Flow "${name}" already exists`);
if (dirty && !confirm(`Discard unsaved changes in "${currentFlow}"?`)) return;
currentFlow = name;
nodes = []; connections = []; panX = 0; panY = 0;
loaded = true;
updatePan();
render();
document.getElementById('new-flow-name').value = '';
await saveFlow();
await refreshFlowList();
}
function log(msg) {
const c = document.getElementById('console');
const safe = escapeHtml(String(msg));
c.innerHTML += `<div>[${new Date().toLocaleTimeString()}] ${safe}</div>`;
while (c.children.length > 100) c.removeChild(c.firstChild);
c.scrollTop = c.scrollHeight;
}
function escapeHtml(s){return String(s).replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;').replace(/"/g,'&quot;');}
// A JS string literal for use inside an onclick="..." attribute
function jsArg(s){return escapeHtml(JSON.stringify(String(s)));}
function reversePorts(e, id) {
e.stopPropagation();
const node = nodes.find(n => n.id === id);
if (!node) return;
node.reversed = !node.reversed;
dirty = true;
render();
}
function duplicateNode(e, id) {
e.stopPropagation();
const node = nodes.find(n => n.id === id);
if (!node || node.type === 'start') return;
// Generate a unique ID
const newId = node.type + '_' + Math.random().toString(36).substr(2, 5);
// Deep copy the node configuration
const newNode = {
id: newId, type: node.type,
x: Number(node.x) + 40, y: Number(node.y) + 40,
config: JSON.parse(JSON.stringify(node.config))
};
nodes.push(newNode);
selectedNodeId = newId;
dirty = true;
render();
// Small delay to ensure render is complete
setTimeout(() => openConfig(newNode), 50);
log(`Duplicated ${id} to ${newId}`);
}
function addNode(type) {
if (type === 'start' && nodes.some(n => n.type === 'start')) {
log("⚠ Only one Start node allowed per flow.");
return;
}
const id = type + '_' + Math.random().toString(36).substr(2, 5);
nodes.push({
id, type,
x: Math.round((50 + Math.random()*100) / 20) * 20,
y: Math.round((50 + Math.random()*100) / 20) * 20,
config: getDefaultConfig(type)
});
dirty = true;
render();
log(`Added node: ${id}`);
}
function getDefaultConfig(type) {
if (type === 'start') return { mode: 'manual', schedType: 'period', interval: 60, cron: '* * * * *', enabled: false, immediate: false, anchor: 'start', path: '' };
if (type === 'read_table') return { table: '' };
if (type === 'write_table') return { table: '', write_mode: 'append', data: '{\n  "key": "{{node_id.property}}"\n}' };
if (type === 'loop') return { count: 1 };
if (type === 'http') return { url: 'https://', method: 'GET', headers: '', body: '' };
if (type === 'delay') return { ms: 1000 };
if (type === 'condition') return { value1: '', op: '==', value2: '' };
if (type === 'transform') return { script: 'SET output = {{http_1.status}} + 10' };
if (type === 'telegram') return { token: 'TOKEN', method: 'sendMessage', chat_id: 'ID', text: 'Hello', url: '', caption: '' };
  if (type === 'loop_array') return { array: '' };
  if (type === 'break_loop') return { loop_id: '' };
return {};
}
function getNodeHelp(t){return{start:'◈ Trigger: manual, schedule (interval/cron), or webhook',http:'⇄ HTTP GET/POST/PUT/DELETE with variables',condition:'⎇ Compare values, branch true/false',delay:'⏱ Pause N ms',transform:'ƒ Math with SET key=expr',loop:'⟳ Repeat N times, body/done ports',telegram:'✉ sendMessage/sendPhoto',read_table:'⇱ Load JSON from /tables/',write_table:'⇲ Append/overwrite JSON to table',loop_array:'⊟ Iterate array from previous node',break_loop:'⎋ Exit current loop'}[t]||'';}

function render() {
const canvas = document.getElementById('canvas-inner');
const svg = document.getElementById('svg-connections');
document.querySelectorAll('.node').forEach(n => n.remove());
svg.innerHTML = '';
nodes.forEach(node => {
const el = document.createElement('div');
el.className = 'node' + (node.reversed ? ' reversed' : '');
el.setAttribute('data-id', node.id);
el.style.left = node.x + 'px';
el.style.top = node.y + 'px';
let color = 'var(--trigger)';
if(['http', 'delay', 'transform'].includes(node.type)) color = 'var(--action)';
if(node.type === 'condition' || node.type === 'loop' || node.type === 'loop_array') color = 'var(--logic)';
if(node.type === 'start') color = 'var(--trigger)';
if(node.type === 'telegram') color = '#0088cc';
if(['read_table', 'write_table'].includes(node.type)) color = 'var(--table)';
if(node.type === 'break_loop') color = '#e34c26';
let icon = '◈';
if(node.type==='http') icon='⇄';
if(node.type==='condition') icon='⎇';
if(node.type==='delay') icon='⏱';
if(node.type==='transform') icon='ƒ';
if(node.type==='loop') icon='⟳';
if(node.type==='telegram') icon='✉';
if(node.type==='read_table') icon='⇱';
if(node.type==='write_table') icon='⇲';
if(node.type==='loop_array') icon='⊟';
if(node.type==='break_loop') icon='⎋';
el.innerHTML = `
<div class="node-header">
<div class="node-icon" style="background:${color}"></div>
<span>${escapeHtml(node.id)}</span>
</div>
<div class="node-rev-btn" onmousedown="reversePorts(event, ${jsArg(node.id)})" title="Reverse Ports">⇆</div>
${node.type !== 'start' ? `<div class="node-clone-btn" onmousedown="duplicateNode(event, ${jsArg(node.id)})" title="Clone Node">⧉</div>` : ''}
`;
if (node.type === 'start') {
let info = String(node.config.mode).toUpperCase();
if (node.config.mode === 'schedule') info += node.config.schedType === 'cron' ? `: ${node.config.cron}` : `: ${node.config.interval}s`;
el.innerHTML += `<div class="node-label">${escapeHtml(info)}</div>`;
el.innerHTML += `<div class="port out" onmousedown="startConnect(event, ${jsArg(node.id)}, 'out')"></div>`;
}
else if (node.type === 'condition') {
el.innerHTML += `<div class="port in" onmouseup="endConnect(${jsArg(node.id)}, 'in')"></div>`;
el.innerHTML += `
<div class="port out" style="top:14px" onmousedown="startConnect(event, ${jsArg(node.id)}, 'true')">
<span class="port-label">1</span>
</div>
<div class="port out" style="top:33px" onmousedown="startConnect(event, ${jsArg(node.id)}, 'false')">
<span class="port-label">0</span>
</div>
`;
} else if (node.type === 'loop') {
el.innerHTML += `<div class="node-label">COUNT: ${escapeHtml(node.config.count)}</div>`;
el.innerHTML += `<div class="port in" onmouseup="endConnect(${jsArg(node.id)}, 'in')"></div>`;
el.innerHTML += `
<div class="port out" style="top:14px" onmousedown="startConnect(event, ${jsArg(node.id)}, 'done')">
<span class="port-label">🞪</span>
</div>
<div class="port out" style="top:33px" onmousedown="startConnect(event, ${jsArg(node.id)}, 'body')">
<span class="port-label">⟳</span>
</div>
<div style="font-size:0.6rem; color:var(--accent); text-align:center; font-weight:bold" class="loop-counter"></div>
`;
} else if (node.type === 'loop_array') {
el.innerHTML += `<div class="node-label">ARRAY LOOP</div>`;
el.innerHTML += `<div class="port in" onmouseup="endConnect(${jsArg(node.id)}, 'in')"></div>`;
el.innerHTML += `
<div class="port out" style="top:14px" onmousedown="startConnect(event, ${jsArg(node.id)}, 'done')">
<span class="port-label">🞪</span>
</div>
<div class="port out" style="top:33px" onmousedown="startConnect(event, ${jsArg(node.id)}, 'body')">
<span class="port-label">⟳</span>
</div>
<div style="font-size:0.6rem; color:var(--accent); text-align:center; font-weight:bold" class="loop-counter"></div>
`;
} else if (node.type === 'telegram') {
el.innerHTML += `<div class="node-label">${escapeHtml(node.config.method)}</div>`;
el.innerHTML += `<div class="port in" onmouseup="endConnect(${jsArg(node.id)}, 'in')"></div>`;
el.innerHTML += `<div class="port out" onmousedown="startConnect(event, ${jsArg(node.id)}, 'out')"></div>`;
} else if (node.type === 'delay') {
el.innerHTML += `<div class="node-label">WAIT: ${escapeHtml(node.config.ms)}ms</div>`;
el.innerHTML += `<div class="port in" onmouseup="endConnect(${jsArg(node.id)}, 'in')"></div>`;
el.innerHTML += `<div class="port out" onmousedown="startConnect(event, ${jsArg(node.id)}, 'out')"></div>`;
} else {
el.innerHTML += `<div class="port in" onmouseup="endConnect(${jsArg(node.id)}, 'in')"></div>`;
el.innerHTML += `<div class="port out" onmousedown="startConnect(event, ${jsArg(node.id)}, 'out')"></div>`;
}
if (node.id === selectedNodeId) el.classList.add('selected');
el.onmousedown = (e) => {
if(e.target.closest('.port') || e.target.closest('.node-clone-btn')) return;
document.querySelectorAll('.node').forEach(n => n.classList.remove('selected'));
el.classList.add('selected');
selectedNodeId = node.id;
dragInfo = { active: true, node, offset: { x: e.clientX - node.x - panX, y: e.clientY - node.y - panY } };
dragDist = 0;
};
el.onclick = (e) => {
if(dragDist > 4) return;
if(e.target.closest('.port') || e.target.closest('.node-clone-btn')) return;
e.stopPropagation();
openConfig(node);
};
canvas.appendChild(el);
});
connections.forEach(conn => drawLine(conn));
}
function drawLine(conn) {
const from = nodes.find(n => n.id === conn.from);
const to = nodes.find(n => n.id === conn.to);
if (!from || !to) return;
const svg = document.getElementById('svg-connections');
const path = document.createElementNS('http://www.w3.org/2000/svg', 'path');
let yOffsetFrom = 14; 
if (from.type === 'condition' || from.type === 'loop' || from.type === 'loop_array') {
yOffsetFrom = (conn.fromPort === 'true' || conn.fromPort === 'done') ? 14 : 33;
}
const outX = from.reversed ? 12 : 185;
const inX = to.reversed ? 185 : 12;
const x1 = from.x + outX, y1 = from.y + yOffsetFrom + 4 + 3;
const x2 = to.x + inX, y2 = to.y + 14 + 4 + 3;
const cp = Math.max(Math.abs(x2 - x1) * 0.7, 50);
const cp1x = from.reversed ? x1 - cp : x1 + cp;
const cp2x = to.reversed ? x2 + cp : x2 - cp;
path.setAttribute('d', `M ${x1} ${y1} C ${cp1x} ${y1}, ${cp2x} ${y2}, ${x2} ${y2}`);
svg.appendChild(path);
// Add delete button at midpoint of Bezier curve (t=0.5)
const mx = 0.125 * x1 + 0.375 * cp1x + 0.375 * cp2x + 0.125 * x2;
const my = (y1 + y2) / 2;
const fobj = document.createElementNS('http://www.w3.org/2000/svg', 'foreignObject');
fobj.setAttribute('x', mx - 8);
fobj.setAttribute('y', my - 8);
fobj.setAttribute('width', 16);
fobj.setAttribute('height', 16);
const btn = document.createElement('div');
btn.className = 'conn-del-btn';
btn.innerHTML = '×';
btn.onclick = () => deleteConnection(nodes.indexOf(from), nodes.indexOf(to), conn);
fobj.appendChild(btn);
svg.appendChild(fobj);
}
function deleteConnection(fIdx, tIdx, conn) {
connections = connections.filter(c => c !== conn);
dirty = true;
render();
log("Connection removed.");
}
window.onmousemove = (e) => {
if (isPanning) {
panX = e.clientX - startPanX;
panY = e.clientY - startPanY;
updatePan();
} else if (dragInfo.active) {
const newX = e.clientX - dragInfo.offset.x - panX;
const newY = e.clientY - dragInfo.offset.y - panY;
dragDist = Math.abs(newX - dragInfo.node.x) + Math.abs(newY - dragInfo.node.y);
const x = Math.round(newX / 20) * 20, y = Math.round(newY / 20) * 20;
if (x === dragInfo.node.x && y === dragInfo.node.y) return;
dragInfo.node.x = x;
dragInfo.node.y = y;
dirty = true;
render();
}
};
window.onmouseup = () => { 
  isPanning = false;
  dragInfo.active = false; 
};
window.onbeforeunload = (e) => { if (dirty) e.preventDefault(); };
window.onkeydown = (e) => {
if(e.key === "Delete" && selectedNodeId && document.activeElement.tagName !== "INPUT" && document.activeElement.tagName !== "TEXTAREA" && !isAnyModalOpen()) {
deleteNode();
}
};
function startConnect(e, id, port) {
e.stopPropagation();
connInfo = { active: true, from: id, fromPort: port };
}
function endConnect(id, port) {
if (connInfo.active && connInfo.from !== id) {
const dup = connections.some(c => c.from === connInfo.from && c.fromPort === connInfo.fromPort && c.to === id);
if (!dup) {
connections.push({ from: connInfo.from, fromPort: connInfo.fromPort, to: id });
dirty = true;
render();
}
connInfo.active = false;
}
}
function openConfig(node, force = false) {
if (!force && isAnyModalOpen()) return;
selectedNodeId = node.id;
const panel = document.getElementById('config-panel');
const fields = document.getElementById('cfg-fields');
const help = document.getElementById('node-help');
panel.classList.add('open');
document.getElementById('cfg-node-title').innerText = `Config: ${node.id}`;
help.innerHTML = getNodeHelp(node.type);
let html = '';
let keys = Object.keys(node.config);
if (node.type === 'start') {
  const sOrder = ['mode', 'schedType', 'cron', 'interval', 'immediate', 'anchor', 'path'];
  keys.sort((a,b) => (sOrder.indexOf(a) === -1 ? 99 : sOrder.indexOf(a)) - (sOrder.indexOf(b) === -1 ? 99 : sOrder.indexOf(b)));
}
for (let key of keys) {
if (key === 'mode' && node.type === 'start') {
html += `<label>Mode</label><select id="cfg-${key}" onchange="redrawConfig(${jsArg(node.id)})">
<option value="manual" ${node.config[key]=='manual'?'selected':''}>Manual</option>
<option value="schedule" ${node.config[key]=='schedule'?'selected':''}>Schedule</option>
<option value="webhook" ${node.config[key]=='webhook'?'selected':''}>Webhook</option>
</select>`;
if (node.config.mode === 'webhook') {
  const p = node.config.path || node.id;
  const pub = webhookBase() + p.replace(/^\/+|\/+$/g, '');
  html += `<label>Webhook URL (${tunnel.url ? 'public, through the tunnel' : 'local network only: the tunnel is not connected'})</label><div class="copyable-url" onclick="copyToClipboard(${jsArg(pub)})" title="Click to copy">${escapeHtml(pub)}</div>`;
}
} else if (key === 'path' && node.type === 'start') {
  if (node.config.mode === 'webhook') {
html += `<label>Webhook Path (optional)</label><input id="cfg-${key}" value="${escapeHtml(node.config[key])}" placeholder="e.g. my-trigger (default is node ID)">`;
  } else {
continue;
  }
} else if (key === 'op') {
html += `<label>Operator</label><select id="cfg-${key}">
<option value="==" ${node.config[key]=='=='?'selected':''}>Equals (==)</option>
<option value="!=" ${node.config[key]=='!='?'selected':''}>Not Equals (!=)</option>
<option value=">" ${node.config[key]=='>'?'selected':''}>Greater Than (&gt;)</option>
<option value="<" ${node.config[key]=='<'?'selected':''}>Less Than (&lt;)</option>
<option value=">=" ${node.config[key]=='>='?'selected':''}>Greater or Equal (&gt;=)</option>
<option value="<=" ${node.config[key]=='<='?'selected':''}>Less or Equal (&lt;=)</option>
<option value="contains" ${node.config[key]=='contains'?'selected':''}>Contains</option>
<option value="n-contains" ${node.config[key]=='n-contains'?'selected':''}>Not Contains</option>
<option value="empty" ${node.config[key]=='empty'?'selected':''}>Is Empty</option>
<option value="n-empty" ${node.config[key]=='n-empty'?'selected':''}>Is Not Empty</option>
</select>`;
} else if (key === 'method') {
if (node.type === 'telegram') {
html += `<label>Method</label><select id="cfg-${key}" onchange="redrawConfig(${jsArg(node.id)})">
<option value="sendMessage" ${node.config[key]=='sendMessage'?'selected':''}>sendMessage</option>
<option value="sendPhoto" ${node.config[key]=='sendPhoto'?'selected':''}>sendPhoto</option>
</select>`;
} else {
html += `<label>Method</label><select id="cfg-${key}">
<option value="GET" ${node.config[key]=='GET'?'selected':''}>GET</option>
<option value="POST" ${node.config[key]=='POST'?'selected':''}>POST</option>
<option value="PUT" ${node.config[key]=='PUT'?'selected':''}>PUT</option>
<option value="PATCH" ${node.config[key]=='PATCH'?'selected':''}>PATCH</option>
<option value="DELETE" ${node.config[key]=='DELETE'?'selected':''}>DELETE</option>
</select>`;
}

} else if (node.type === 'read_table' && key === 'table') {
html += `<label>Table Name</label><input id="cfg-${key}" value="${escapeHtml(node.config[key])}" placeholder="e.g. users">`;
} else if (node.type === 'write_table') {
if (key === 'table') {
html += `<label>Table Name</label><input id="cfg-${key}" value="${escapeHtml(node.config[key])}" placeholder="e.g. users">`;
} else if (key === 'write_mode') {
html += `<label>Write Mode</label><select id="cfg-${key}">
<option value="append" ${node.config[key]=='append'?'selected':''}>Append Row</option>
<option value="overwrite" ${node.config[key]=='overwrite'?'selected':''}>Overwrite All Data</option>
</select>`;
} else if (key === 'data') {
html += `<label>JSON Data to Write</label><textarea id="cfg-${key}" rows="3" style="width:100%; background:#0d1117; color:white; border:1px solid var(--node-border); border-radius:6px; font-family:monospace">${escapeHtml(node.config[key])}</textarea>`;
}
} else if (node.type === 'loop_array' && key === 'array') {
html += `<label>Array Variable (e.g. {{read_table_1.data}})</label><input id="cfg-${key}" value="${escapeHtml(node.config[key])}">`;
} else if (node.type === 'break_loop' && key === 'loop_id') {
let loopNodes = nodes.filter(n => n.type === 'loop' || n.type === 'loop_array');
let opts = '<option value="">-- Innermost loop --</option>';
loopNodes.forEach(ln => {
opts += `<option value="${escapeHtml(ln.id)}" ${node.config[key] === ln.id ? 'selected' : ''}>${escapeHtml(ln.id)}</option>`;
});
html += `<label>Target Loop to Break</label><select id="cfg-${key}">${opts}</select>`;
} else if (node.type === 'http' && key === 'headers') {
html += `<label>Headers (Key: Value)</label><textarea id="cfg-${key}" rows="2" style="width:100%; background:#0d1117; color:white; border:1px solid var(--node-border); border-radius:6px; font-family:monospace">${escapeHtml(node.config[key])}</textarea>`;
} else if (node.type === 'http' && key === 'body') {
html += `<label>Body</label><textarea id="cfg-${key}" rows="3" style="width:100%; background:#0d1117; color:white; border:1px solid var(--node-border); border-radius:6px; font-family:monospace">${escapeHtml(node.config[key])}</textarea>`;
} else if (node.type === 'transform' && key === 'script') {
html += `<label>Script Instructions (e.g. SET temp = 25)</label><textarea id="cfg-${key}" rows="5" style="width:100%; background:#0d1117; color:white; border:1px solid var(--node-border); border-radius:6px; font-family:monospace">${escapeHtml(node.config[key])}</textarea>`;
} else if (key === 'schedType' && node.type === 'start') {
let d = (node.config.mode === 'schedule') ? 'block' : 'none';
html += `<div style="display:${d}"><label>Schedule Type</label><select id="cfg-${key}" onchange="redrawConfig(${jsArg(node.id)})">
<option value="period" ${node.config[key]=='period'?'selected':''}>Period (Interval)</option>
<option value="cron" ${node.config[key]=='cron'?'selected':''}>Cron (Time Expression)</option>
</select></div>`;
} else if (key === 'anchor' && node.type === 'start') {
let d = (node.config.mode === 'schedule' && node.config.schedType === 'period') ? 'block' : 'none';
html += `<div style="display:${d}"><label>Next Run After</label><select id="cfg-${key}">
<option value="start" ${node.config[key]=='start'?'selected':''}>Start of Flow</option>
<option value="end" ${node.config[key]=='end'?'selected':''}>End of Flow</option>
</select></div>`;
} else if (key === 'immediate' && node.type === 'start') {
let d = (node.config.mode === 'schedule' && node.config.schedType === 'period') ? 'block' : 'none';
html += `<div style="display:${d}"><label><input type="checkbox" id="cfg-${key}" style="width:auto; margin-bottom:10px" ${node.config[key] ? 'checked' : ''}> Run Immediately on Activation</label></div>`;
} else if (key === 'last_run' || key === 'last_finished' || key === 'enabled') {  // the first two come from old files
continue;
} else {
// Decide visibility for Start node fields
let display = 'block';
if (node.type === 'start') {
  if (node.config.mode !== 'schedule') {
if (['schedType', 'interval', 'cron', 'immediate', 'anchor'].includes(key)) display = 'none';
  } else {
// We are in Schedule mode
if (node.config.schedType === 'period') {
   if (key === 'cron') display = 'none';
} else if (node.config.schedType === 'cron') {
   if (['interval', 'immediate', 'anchor'].includes(key)) display = 'none';
}
  }
}
if (node.type === 'telegram') {
if (node.config.method === 'sendMessage' && (key === 'url' || key === 'caption')) display = 'none';
if (node.config.method === 'sendPhoto' && key === 'text') display = 'none';
}
html += `<div style="display:${display}"><label>${key}</label><input id="cfg-${key}" value="${escapeHtml(node.config[key])}"></div>`;
}
}
fields.innerHTML = html;
}
const numericKeys = ['ms', 'interval', 'count'];
// Copies the form into the node. Fields that are not shown keep their value.
function readConfigForm(node) {
for (let key in node.config) {
const el = document.getElementById(`cfg-${key}`);
if (!el) continue;
if (el.type === 'checkbox') node.config[key] = el.checked;
else if (numericKeys.includes(key)) node.config[key] = parseInt(el.value, 10) || 0;
else node.config[key] = el.value;
}
dirty = true;
}
function redrawConfig(id) {
const node = nodes.find(n => n.id === id);
if (!node) return;
readConfigForm(node);
openConfig(node, true);
}
function closeConfig() {
const node = nodes.find(n => n.id === selectedNodeId);
if (!node) return;
readConfigForm(node);
document.getElementById('config-panel').classList.remove('open');
render();
log(`Updated config for ${selectedNodeId}`);
}
function deleteNode() {
nodes = nodes.filter(n => n.id !== selectedNodeId);
connections = connections.filter(c => c.from !== selectedNodeId && c.to !== selectedNodeId);
dirty = true;
document.getElementById('config-panel').classList.remove('open');
render();
log(`Deleted node ${selectedNodeId}`);
}
async function saveFlow() {
if (!loaded) { log(`⚠ Flow ${currentFlow} is not loaded, nothing to save.`); return false; }
const ok = await send(`/api/flow?name=${encodeURIComponent(currentFlow)}`, {
method: 'POST',
body: JSON.stringify({ nodes, connections, pan: {x: panX, y: panY} })
});
if (ok) { dirty = false; log(`Flow ${currentFlow} saved.`); }
return ok;
}
async function deleteCurrentFlow() {
if(!confirm(`Delete flow "${currentFlow}"?`)) return;
if (!await send(`/api/flow?name=${encodeURIComponent(currentFlow)}`, { method: 'DELETE' })) return;
dirty = false; loaded = false;
currentFlow = "default";
await refreshFlowList();
await openFlow(currentFlow);
}
async function runFlow() {
// The device runs the saved version, so save first or old steps would run
if (dirty && !await saveFlow()) return;
log(`Triggering flow ${currentFlow}...`);
await send(`/api/run?name=${encodeURIComponent(currentFlow)}`);
}
async function stopFlow() {
log("Sending stop request...");
document.querySelectorAll('.node').forEach(n => n.classList.remove('executing'));
await send('/api/stop');
}
function openWifiConfig() {
if (isAnyModalOpen()) return;
document.getElementById('wifi-ssid').value = wifiData.ssid || '';
document.getElementById('wifi-pass').value = '';
document.getElementById('wifi-panel').classList.add('open');
}
async function saveWifi() {
const ssid = document.getElementById('wifi-ssid').value;
const pass = document.getElementById('wifi-pass').value;
if(!ssid) return alert("SSID required");
log("Saving WiFi config...");
if (!await send('/api/wifi', { method: 'POST', body: JSON.stringify({ ssid, pass }) })) return;
alert("Settings saved. The device restarts and joins the network, its address may change.");
setTimeout(() => location.reload(), 5000);
}
async function openSettings() {
if (isAnyModalOpen()) return;
try {
const s = await (await fetchWithLoader('/api/settings')).json();
document.getElementById('set-pass').value = '';
document.getElementById('set-pass').placeholder = s.hasPass ? 'Leave empty to keep the current one' : 'Not set, at least 8 characters';
document.getElementById('set-nopass').checked = false;
document.getElementById('set-nopass-row').style.display = s.hasPass ? 'block' : 'none';
document.getElementById('set-tz').value = s.tz || localTimeZone();
document.getElementById('settings-panel').classList.add('open');
} catch(e) { log("⚠ Could not read settings."); }
}
// Current offset of this computer as a POSIX zone (sign is inverted there)
function localTimeZone() {
const west = new Date().getTimezoneOffset(), a = Math.abs(west);
if (!west) return 'UTC0';
const hh = String(Math.floor(a / 60)).padStart(2, '0'), mm = a % 60 ? String(a % 60).padStart(2, '0') : '';
return `<${west < 0 ? '+' : '-'}${hh}${mm}>${west < 0 ? '-' : ''}${Math.floor(a / 60)}${mm ? ':' + mm : ''}`;
}
async function saveSettings() {
const body = { tz: document.getElementById('set-tz').value.trim() };
const pass = document.getElementById('set-pass').value;
if (pass) body.pass = pass;
else if (document.getElementById('set-nopass').checked) body.pass = '';
if (!await send('/api/settings', { method: 'POST', body: JSON.stringify(body) })) return;
document.getElementById('settings-panel').classList.remove('open');
log("Settings saved.");
if ('pass' in body) document.getElementById('pass-warning').style.display = body.pass ? 'none' : 'block';
if (body.pass) alert('Password saved. The browser will now ask for it: user name "admin".');
}
async function uploadFirmware() {
const file = document.getElementById('ota-file').files[0];
if (!file) return alert('Choose a .bin file');
if (dirty && !confirm('Unsaved changes in the flow will be lost. Continue?')) return;
const btn = document.getElementById('ota-btn');
btn.disabled = true;
btn.innerText = 'Uploading, do not switch off...';
const form = new FormData();
form.append('firmware', file);
const ok = await send('/api/ota', { method: 'POST', body: form });
btn.disabled = false;
btn.innerText = 'Update firmware';
if (!ok) return;
dirty = false;
alert('Firmware updated, the device is restarting.');
setTimeout(() => location.reload(), 8000);
}
let tunnel = { enabled: false, host: '', port: 443, protocol: 'wss', subdomain: '', hasToken: false, url: '' };
function webhookBase() {
return tunnel.url ? `https://${tunnel.url}/webhook/` : `http://${window.location.host}/webhook/`;
}
async function loadTunnel() {
try { tunnel = await (await fetchWithLoader('/api/tunnel/config')).json(); } catch(e) {}
}
async function openTunnelPanel() {
if (isAnyModalOpen()) return;
await loadTunnel();
document.getElementById('tunnel-enabled').checked = tunnel.enabled;
for (const key of ['protocol', 'host', 'port', 'subdomain']) document.getElementById('tunnel-' + key).value = tunnel[key];
document.getElementById('tunnel-token').value = '';
document.getElementById('tunnel-token').placeholder = tunnel.hasToken ? 'Leave empty to keep the current one' : 'From the server settings';
document.getElementById('tunnel-state').innerText = tunnel.url ? `Connected: ${tunnel.url}` : 'Not connected';
document.getElementById('tunnel-panel').classList.add('open');
}
async function saveTunnelConfig() {
const val = key => document.getElementById('tunnel-' + key).value.trim();
const body = { enabled: document.getElementById('tunnel-enabled').checked, protocol: val('protocol'), host: val('host'),
port: parseInt(val('port')) || 443, token: val('token'), subdomain: val('subdomain') };
if (!await send('/api/tunnel/config', { method: 'POST', body: JSON.stringify(body) })) return;
log(`Tunnel settings saved. Enabled: ${body.enabled}`);
document.getElementById('tunnel-panel').classList.remove('open');
loadTunnel();
}
loadTunnel().then(() => init());
</script>
</body>
</html>
)rawliteral";

#endif
