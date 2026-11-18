import { AXES, BUTTONS, DEADZONE, INVERT_THROTTLE, SEND_HZ, ATTRACT_AFTER_MS } from './config.js';
import { initialState, step, MODES } from './flightModel.js';
import { SerialLink } from './serialLink.js';
import { drawHud } from './hud.js';

// Light bits, see docs/serial-protocol.md
const L = { NAV_L: 1, NAV_R: 2, TAIL: 4, COCKPIT: 8, GUN_L: 16, GUN_R: 32 };

const ui = {
  mode: MODES.FBW,
  throttle: 0,
  switches: { master: false, start: false, guns: false },
  nanoConnected: false,
  attract: true,
};
let state = initialState();
let lastInputMs = 0;
let firing = false;
const keys = new Set();
const prevButtons = {};

const link = new SerialLink((sw) => { ui.switches = sw; lastInputMs = Date.now(); });

// ---------- Input ----------
const dz = (v) => (Math.abs(v) < DEADZONE ? 0 : v);

function readGamepad() {
  const pads = navigator.getGamepads ? [...navigator.getGamepads()].filter(Boolean) : [];
  return pads[0] || null;
}

function buttonPressedOnce(pad, idx) {
  const now = !!pad.buttons[idx]?.pressed;
  const was = prevButtons[idx] || false;
  prevButtons[idx] = now;
  return now && !was;
}

function readInput() {
  const pad = readGamepad();
  let roll = 0, pitch = 0, twist = 0;
  if (pad) {
    roll = dz(pad.axes[AXES.roll] ?? 0);
    pitch = dz(pad.axes[AXES.pitch] ?? 0);
    twist = dz(pad.axes[AXES.twist] ?? 0);
    const t = pad.axes[AXES.throttle];
    if (t !== undefined) ui.throttle = INVERT_THROTTLE ? (1 - t) / 2 : (1 + t) / 2;
    firing = !!pad.buttons[BUTTONS.trigger]?.pressed;
    if (buttonPressedOnce(pad, BUTTONS.modeToggle)) toggleMode();
    renderAxisMonitor(pad);
  }
  // Keyboard fallback for development without the stick
  if (keys.has('ArrowLeft')) roll = -1;
  if (keys.has('ArrowRight')) roll = 1;
  if (keys.has('ArrowUp')) pitch = -1;   // stick forward = nose down
  if (keys.has('ArrowDown')) pitch = 1;
  if (keys.has('KeyW')) ui.throttle = Math.min(1, ui.throttle + 0.01);
  if (keys.has('KeyS')) ui.throttle = Math.max(0, ui.throttle - 0.01);
  if (keys.size) firing = keys.has('Space');

  if (roll || pitch || twist || firing || keys.size) lastInputMs = Date.now();
  return { roll, pitch, twist, throttle: ui.throttle };
}

function toggleMode() {
  ui.mode = ui.mode === MODES.FBW ? MODES.MANUAL : MODES.FBW;
  document.getElementById('mode').textContent = ui.mode === MODES.FBW ? 'Fly-by-wire' : 'Manual';
}

// ---------- Sim loop ----------
const dt = 1 / SEND_HZ;
setInterval(() => {
  const input = readInput();
  ui.attract = Date.now() - lastInputMs > ATTRACT_AFTER_MS && !ui.switches.master;

  if (ui.attract) {
    // Gentle demo banking while nobody is flying
    const t = Date.now() / 1000;
    state = { ...state, bank: Math.sin(t / 3) * 20, pitch: Math.sin(t / 5) * 5, stalled: false, shake: 0 };
  } else {
    const engineOn = ui.switches.master && ui.switches.start;
    state = step(state, { ...input, engineOn }, dt, ui.mode);
  }

  const engineOn = ui.switches.master && ui.switches.start;
  let lights = L.NAV_L | L.NAV_R | L.TAIL;
  if (ui.switches.master) lights |= L.COCKPIT;
  if (firing && ui.switches.guns && ui.switches.master && Math.random() < 0.6) lights |= L.GUN_L | L.GUN_R;

  link.send({
    bank: state.bank,
    pitch: state.pitch,
    prop: ui.attract ? 15 : engineOn ? 20 + ui.throttle * 80 : 0,
    lights,
    shake: ui.switches.master ? state.shake : 0,
  });
  ui.nanoConnected = link.connected;
}, 1000 / SEND_HZ);

// ---------- Render loop ----------
const canvas = document.getElementById('hud');
const ctx = canvas.getContext('2d');
function frame() {
  const { clientWidth: w, clientHeight: h } = canvas;
  if (canvas.width !== w || canvas.height !== h) { canvas.width = w; canvas.height = h; }
  drawHud(ctx, w, h, state, ui);
  requestAnimationFrame(frame);
}
requestAnimationFrame(frame);

// ---------- UI wiring ----------
document.getElementById('connect').addEventListener('click', async () => {
  if (!SerialLink.supported()) { alert('Use Chrome or Edge: this browser has no Web Serial.'); return; }
  try { await link.connect(); } catch (e) { console.warn(e); }
});
document.getElementById('modeBtn').addEventListener('click', toggleMode);

// Without the Nano, these keys stand in for the panel switches.
window.addEventListener('keydown', (e) => {
  keys.add(e.code);
  if (!link.connected) {
    if (e.code === 'KeyM') ui.switches = { ...ui.switches, master: !ui.switches.master };
    if (e.code === 'KeyE') ui.switches = { ...ui.switches, start: !ui.switches.start };
    if (e.code === 'KeyG') ui.switches = { ...ui.switches, guns: !ui.switches.guns };
  }
  if (e.code === 'KeyF') toggleMode();
  if (e.code === 'Space') e.preventDefault();
});
window.addEventListener('keyup', (e) => keys.delete(e.code));

function renderAxisMonitor(pad) {
  const el = document.getElementById('axes');
  if (!el.open) return;
  el.querySelector('pre').textContent =
    `${pad.id}\n\n` +
    pad.axes.map((v, i) => `axis ${i}: ${v.toFixed(2)}`).join('\n') +
    '\n\npressed buttons: ' + pad.buttons.map((b, i) => (b.pressed ? i : null)).filter((x) => x !== null).join(', ');
}
