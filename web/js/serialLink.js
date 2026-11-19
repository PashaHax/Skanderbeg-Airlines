// Web Serial link to the flight computer (Nano). Format: docs/serial-protocol.md
import { BAUD } from './config.js';

// Parses one "T,..." telemetry line. Returns null if the line is malformed.
export function parseTelemetry(line) {
  const p = line.split(',');
  if (p[0] !== 'T' || p.length !== 14) return null;
  const n = p.slice(1).map(Number);
  if (n.some(Number.isNaN)) return null;
  const flags = n[7];
  return {
    bank: n[0] / 10,
    pitch: n[1] / 10,
    heading: n[2],
    airspeed: n[3],
    altitude: n[4],
    rpm: n[5],
    throttle: n[6],
    master: !!(flags & 1),
    engine: !!(flags & 2),
    firing: !!(flags & 4),
    stalled: !!(flags & 8),
    fbw: !!(flags & 16),
    attract: !!(flags & 32),
    mission: !!(flags & 64),
    stickX: n[8] / 100,
    stickY: n[9] / 100,
    servoBank: n[10] / 10,
    servoPitch: n[11] / 10,
    shake: n[12],
  };
}

export class SerialLink {
  constructor(onTelemetry) {
    this.onTelemetry = onTelemetry;
    this.port = null;
    this.writer = null;
    this.connected = false;
  }

  static supported() {
    return 'serial' in navigator;
  }

  async connect() {
    this.port = await navigator.serial.requestPort();
    await this.port.open({ baudRate: BAUD });
    this.writer = this.port.writable.getWriter();
    this.connected = true;
    this.readLoop();
  }

  async readLoop() {
    const decoder = new TextDecoderStream();
    this.port.readable.pipeTo(decoder.writable).catch(() => {});
    const reader = decoder.readable.getReader();
    let buf = '';
    try {
      for (;;) {
        const { value, done } = await reader.read();
        if (done) break;
        buf += value;
        let i;
        while ((i = buf.indexOf('\n')) >= 0) {
          const t = parseTelemetry(buf.slice(0, i).trim());
          buf = buf.slice(i + 1);
          if (t) this.onTelemetry(t);
        }
      }
    } catch (e) {
      console.warn('Serial read stopped', e);
    }
    this.connected = false;
  }

  // Single-character commands: 'm' toggle mode, 'r' run mission, 'a' abort mission
  async send(cmd) {
    if (!this.connected || !this.writer) return;
    try {
      await this.writer.write(new TextEncoder().encode(cmd));
    } catch (e) {
      this.connected = false;
    }
  }
}
