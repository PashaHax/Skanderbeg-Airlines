// Telemetry viewer for the flight computer. The exhibit runs without it;
// plug in the laptop to show the HUD and the judges' telemetry graphs.
import { GRAPH_SECONDS, TELEMETRY_HZ } from './config.js';
import { SerialLink } from './serialLink.js';
import { drawHud, drawGraphs } from './hud.js';

let latest = null;
let lastRxMs = 0;
let view = 'hud';
let demo = new URLSearchParams(location.search).has('demo');
const history = [];
const maxHistory = GRAPH_SECONDS * TELEMETRY_HZ;

function onTelemetry(t) {
  latest = t;
  lastRxMs = Date.now();
  history.push(t);
  if (history.length > maxHistory) history.shift();
}

const link = new SerialLink(onTelemetry);

function status() {
  if (demo) return 'Demo data (no hardware)';
  if (!link.connected) return 'Flight computer not connected';
  return Date.now() - lastRxMs < 500 ? 'Flight computer connected' : 'Connected · waiting for telemetry';
}

// ---------- Demo data so the HUD can be developed without hardware ----------
setInterval(() => {
  if (!demo) return;
  const s = Date.now() / 1000;
  const stickX = Math.sin(s / 2) > 0.6 ? 1 : Math.sin(s / 2) < -0.6 ? -1 : 0;
  const prev = latest || { bank: 0, servoBank: 0 };
  const bank = Math.max(-45, Math.min(45, prev.bank + stickX * 60 / TELEMETRY_HZ - (stickX === 0 ? prev.bank * 0.1 : 0)));
  onTelemetry({
    bank, pitch: Math.sin(s / 4) * 8, heading: Math.round((s * 6) % 360), airspeed: Math.round(250 + Math.sin(s / 5) * 60),
    altitude: Math.round(3000 + Math.sin(s / 7) * 400), rpm: 2100, throttle: 65, master: true, engine: true,
    firing: Math.sin(s * 1.3) > 0.95, stalled: false, fbw: true, attract: false, mission: false,
    stickX, stickY: 0, servoBank: prev.servoBank + Math.max(-3.75, Math.min(3.75, bank - prev.servoBank)),
    servoPitch: Math.sin(s / 4) * 8, shake: 0,
  });
}, 1000 / TELEMETRY_HZ);

// ---------- Render ----------
const canvas = document.getElementById('hud');
const ctx = canvas.getContext('2d');
function frame() {
  const { clientWidth: w, clientHeight: h } = canvas;
  if (canvas.width !== w || canvas.height !== h) { canvas.width = w; canvas.height = h; }
  if (view === 'graphs') drawGraphs(ctx, w, h, history, status());
  else drawHud(ctx, w, h, latest, status());
  requestAnimationFrame(frame);
}
requestAnimationFrame(frame);

// ---------- Controls ----------
document.getElementById('connect').addEventListener('click', async () => {
  if (!SerialLink.supported()) { alert('Use Chrome or Edge: this browser has no Web Serial.'); return; }
  try { await link.connect(); demo = false; } catch (e) { console.warn(e); }
});
document.getElementById('viewBtn').addEventListener('click', toggleView);
document.getElementById('modeBtn').addEventListener('click', () => link.send('m'));
document.getElementById('missionBtn').addEventListener('click', () => link.send('r'));

function toggleView() {
  view = view === 'hud' ? 'graphs' : 'hud';
  document.getElementById('viewBtn').textContent = view === 'hud' ? 'Telemetry graphs' : 'Cockpit HUD';
}

window.addEventListener('keydown', (e) => {
  if (e.code === 'KeyT') toggleView();
  if (e.code === 'KeyD') demo = !demo;
});
