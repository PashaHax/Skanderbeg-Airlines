// Web Serial link to the panel Nano. Protocol: docs/serial-protocol.md

export class SerialLink {
  constructor(onSwitches) {
    this.port = null;
    this.writer = null;
    this.onSwitches = onSwitches;
    this.connected = false;
  }

  static supported() {
    return 'serial' in navigator;
  }

  async connect() {
    this.port = await navigator.serial.requestPort();
    await this.port.open({ baudRate: 115200 });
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
          const line = buf.slice(0, i).trim();
          buf = buf.slice(i + 1);
          const m = /^S,([01]),([01]),([01])$/.exec(line);
          if (m) this.onSwitches({ master: m[1] === '1', start: m[2] === '1', guns: m[3] === '1' });
        }
      }
    } catch (e) {
      console.warn('Serial read stopped', e);
    }
    this.connected = false;
  }

  async send({ bank, pitch, prop, lights, shake }) {
    if (!this.connected || !this.writer) return;
    const line = `C,${Math.round(bank)},${Math.round(pitch)},${Math.round(prop)},${lights & 255},${Math.round(shake)}\n`;
    try {
      await this.writer.write(new TextEncoder().encode(line));
    } catch (e) {
      this.connected = false;
    }
  }
}
