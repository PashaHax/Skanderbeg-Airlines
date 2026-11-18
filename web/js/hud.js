// Cockpit-style HUD drawn on a canvas: attitude indicator plus readouts.
import { STALL_WARN_MPH } from './flightModel.js';

export function drawHud(ctx, w, h, s, ui) {
  ctx.clearRect(0, 0, w, h);
  ctx.fillStyle = '#0b0f14';
  ctx.fillRect(0, 0, w, h);

  // Attitude indicator
  const cx = w / 2, cy = h / 2 - 20, r = Math.min(w, h) * 0.3;
  ctx.save();
  ctx.beginPath();
  ctx.arc(cx, cy, r, 0, Math.PI * 2);
  ctx.clip();
  ctx.translate(cx, cy);
  ctx.rotate((-s.bank * Math.PI) / 180);
  const pitchPx = s.pitch * (r / 30);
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

  // Fixed aircraft symbol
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
  ctx.fillText(`${Math.round(s.airspeed)} MPH`, 24, 48);
  ctx.fillText(`${Math.round(s.altitude)} FT`, 24, 80);
  ctx.textAlign = 'right';
  ctx.fillText(`HDG ${String(Math.round(s.heading)).padStart(3, '0')}`, w - 24, 48);
  ctx.fillText(`${s.rpm} RPM`, w - 24, 80);

  ctx.font = '16px system-ui, sans-serif';
  ctx.textAlign = 'left';
  ctx.fillStyle = '#9fb0c0';
  ctx.fillText(`Throttle ${Math.round(ui.throttle * 100)}%`, 24, h - 56);
  ctx.fillText(`Mode: ${ui.mode === 'fbw' ? 'FLY-BY-WIRE' : 'MANUAL'}`, 24, h - 30);
  ctx.textAlign = 'right';
  const sw = ui.switches;
  ctx.fillText(`MASTER ${sw.master ? 'ON' : 'off'} · ENGINE ${sw.start ? 'ON' : 'off'} · GUNS ${sw.guns ? 'ARMED' : 'safe'}`, w - 24, h - 56);
  ctx.fillText(ui.nanoConnected ? 'Nano connected' : 'Nano not connected', w - 24, h - 30);

  // Warnings
  ctx.textAlign = 'center';
  ctx.font = '700 28px system-ui, sans-serif';
  const blink = Math.floor(Date.now() / 300) % 2 === 0;
  if (s.stalled && blink) {
    ctx.fillStyle = '#ff3b30';
    ctx.fillText('STALL', cx, cy + r + 44);
  } else if (s.airspeed < STALL_WARN_MPH && ui.switches.start && blink) {
    ctx.fillStyle = '#ffb000';
    ctx.fillText('LOW AIRSPEED', cx, cy + r + 44);
  }
  if (ui.attract) {
    ctx.fillStyle = '#e6edf3';
    ctx.font = '600 20px system-ui, sans-serif';
    ctx.fillText('Built in Farmingdale, Long Island · Flip MASTER to fly', cx, h - 90);
  }
}
