// Cockpit HUD and judges' telemetry graphs, drawn from flight computer telemetry.
import { STALL_WARN_MPH, BANK_LIMIT, PITCH_LIMIT } from './config.js';

const COLORS = { input: '#ffd400', command: '#4fc3f7', servo: '#ff7a59', grid: '#26313c', text: '#9fb0c0' };

export function drawHud(ctx, w, h, t, status) {
  ctx.clearRect(0, 0, w, h);
  ctx.fillStyle = '#0b0f14';
  ctx.fillRect(0, 0, w, h);

  if (!t) {
    ctx.fillStyle = '#9fb0c0';
    ctx.font = '600 20px system-ui, sans-serif';
    ctx.textAlign = 'center';
    ctx.fillText('Connect the flight computer to see live telemetry', w / 2, h / 2);
    return;
  }

  // Attitude indicator
  const cx = w / 2, cy = h / 2 - 20, r = Math.min(w, h) * 0.3;
  ctx.save();
  ctx.beginPath();
  ctx.arc(cx, cy, r, 0, Math.PI * 2);
  ctx.clip();
  ctx.translate(cx, cy);
  ctx.rotate((-t.bank * Math.PI) / 180);
  const pitchPx = t.pitch * (r / 30);
  ctx.fillStyle = '#3b7dd8';
  ctx.fillRect(-2 * r, -2 * r + pitchPx, 4 * r, 2 * r);
  ctx.fillStyle = '#7a5230';
  ctx.fillRect(-2 * r, pitchPx, 4 * r, 2 * r);
  ctx.strokeStyle = '#fff';
  ctx.lineWidth = 2;
  ctx.beginPath();
  ctx.moveTo(-2 * r, pitchPx);
  ctx.lineTo(2 * r, pitchPx);
  ctx.stroke();
  ctx.lineWidth = 1;
  for (let p = -20; p <= 20; p += 10) {
    if (p === 0) continue;
    const y = pitchPx - p * (r / 30);
    ctx.beginPath();
    ctx.moveTo(-r * 0.25, y);
    ctx.lineTo(r * 0.25, y);
    ctx.stroke();
  }
  ctx.restore();

  ctx.strokeStyle = '#ffd400';
  ctx.lineWidth = 4;
  ctx.beginPath();
  ctx.moveTo(cx - r * 0.5, cy);
  ctx.lineTo(cx - r * 0.15, cy);
  ctx.lineTo(cx, cy + r * 0.08);
  ctx.lineTo(cx + r * 0.15, cy);
  ctx.lineTo(cx + r * 0.5, cy);
  ctx.stroke();
  ctx.lineWidth = 2;
  ctx.strokeStyle = '#ccc';
  ctx.beginPath();
  ctx.arc(cx, cy, r, 0, Math.PI * 2);
  ctx.stroke();

  // Readouts
  ctx.fillStyle = '#e6edf3';
  ctx.font = '600 22px system-ui, sans-serif';
  ctx.textAlign = 'left';
  ctx.fillText(`${t.airspeed} MPH`, 24, 48);
  ctx.fillText(`${t.altitude} FT`, 24, 80);
  ctx.textAlign = 'right';
  ctx.fillText(`HDG ${String(t.heading).padStart(3, '0')}`, w - 24, 48);
  ctx.fillText(`${t.rpm} RPM`, w - 24, 80);

  ctx.font = '16px system-ui, sans-serif';
  ctx.fillStyle = COLORS.text;
  ctx.textAlign = 'left';
  ctx.fillText(`Throttle ${t.throttle}%`, 24, h - 56);
  ctx.fillText(`Mode: ${t.fbw ? 'FLY-BY-WIRE' : 'MANUAL'}`, 24, h - 30);
  ctx.textAlign = 'right';
  ctx.fillText(`MASTER ${t.master ? 'ON' : 'off'} · ENGINE ${t.engine ? 'ON' : 'off'}${t.firing ? ' · GUNS' : ''}`, w - 24, h - 56);
  ctx.fillText(status, w - 24, h - 30);

  // Banners and warnings
  ctx.textAlign = 'center';
  const blink = Math.floor(Date.now() / 300) % 2 === 0;
  ctx.font = '700 28px system-ui, sans-serif';
  if (t.stalled && blink) {
    ctx.fillStyle = '#ff3b30';
    ctx.fillText('STALL', cx, cy + r + 44);
  } else if (t.engine && t.airspeed < STALL_WARN_MPH && blink) {
    ctx.fillStyle = '#ffb000';
    ctx.fillText('LOW AIRSPEED', cx, cy + r + 44);
  }
  ctx.font = '600 20px system-ui, sans-serif';
  ctx.fillStyle = '#e6edf3';
  if (t.mission) ctx.fillText('MISSION IN PROGRESS · move the stick to take over', cx, h - 90);
  else if (t.attract) ctx.fillText('Built in Farmingdale, Long Island · Flip MASTER to fly', cx, h - 90);
}

// Judges' view: stick input vs. flight computer command vs. servo output, last N seconds.
export function drawGraphs(ctx, w, h, history, status) {
  ctx.clearRect(0, 0, w, h);
  ctx.fillStyle = '#0b0f14';
  ctx.fillRect(0, 0, w, h);
  const pad = 56, gap = 48;
  const ch = (h - pad * 2 - gap) / 2;
  plot(ctx, pad, pad, w - pad * 2, ch, history, 'Roll', BANK_LIMIT,
    (s) => s.stickX * BANK_LIMIT, (s) => s.bank, (s) => s.servoBank);
  plot(ctx, pad, pad + ch + gap, w - pad * 2, ch, history, 'Pitch', PITCH_LIMIT,
    (s) => s.stickY * PITCH_LIMIT, (s) => s.pitch, (s) => s.servoPitch);

  ctx.font = '14px system-ui, sans-serif';
  ctx.textAlign = 'left';
  let x = pad;
  for (const [label, color] of [['Stick input (scaled)', COLORS.input], ['Flight computer command', COLORS.command], ['Servo output (rate-limited)', COLORS.servo]]) {
    ctx.fillStyle = color;
    ctx.fillRect(x, h - 30, 14, 4);
    ctx.fillStyle = COLORS.text;
    ctx.fillText(label, x + 20, h - 24);
    x += ctx.measureText(label).width + 48;
  }
  ctx.textAlign = 'right';
  ctx.fillText(status, w - pad, h - 24);
}

function plot(ctx, x, y, w, h, history, title, limit, fIn, fCmd, fServo) {
  ctx.strokeStyle = COLORS.grid;
  ctx.lineWidth = 1;
  ctx.strokeRect(x, y, w, h);
  ctx.beginPath();
  ctx.moveTo(x, y + h / 2);
  ctx.lineTo(x + w, y + h / 2);
  ctx.stroke();
  ctx.fillStyle = '#e6edf3';
  ctx.font = '600 16px system-ui, sans-serif';
  ctx.textAlign = 'left';
  ctx.fillText(`${title} (degrees)`, x, y - 10);
  ctx.fillStyle = COLORS.text;
  ctx.font = '12px system-ui, sans-serif';
  ctx.textAlign = 'right';
  ctx.fillText(`+${limit}`, x - 6, y + 10);
  ctx.fillText('0', x - 6, y + h / 2 + 4);
  ctx.fillText(`-${limit}`, x - 6, y + h - 2);
  if (history.length < 2) return;
  const n = history.length;
  // Servo output first as a wide faded band, so the command line stays visible on top of it.
  const series = [[fServo, COLORS.servo, 6, 0.45], [fCmd, COLORS.command, 2, 1], [fIn, COLORS.input, 2, 1]];
  for (const [f, color, width, alpha] of series) {
    ctx.strokeStyle = color;
    ctx.lineWidth = width;
    ctx.globalAlpha = alpha;
    ctx.beginPath();
    history.forEach((s, i) => {
      const px = x + (i / (n - 1)) * w;
      const v = Math.max(-limit, Math.min(limit, f(s)));
      const py = y + h / 2 - (v / limit) * (h / 2);
      if (i === 0) ctx.moveTo(px, py); else ctx.lineTo(px, py);
    });
    ctx.stroke();
  }
  ctx.globalAlpha = 1;
}
