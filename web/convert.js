// Converts any GIF (or still image) into a 240x240 GIF tuned for the round display.
// Runs entirely in the phone's browser so the ESP32 only has to play the result.
import { parseGIF, decompressFrames, GIFEncoder, quantize, applyPalette } from './giflib.js';

export const SIZE = 240;

// Bilinear scale of an RGBA buffer into the 240x240 output, black outside the circle
function render(src, sw, sh, fit, out) {
  const S = SIZE;
  const scale = fit === 'contain' ? Math.min(S / sw, S / sh) : Math.max(S / sw, S / sh);
  const dw = sw * scale, dh = sh * scale;
  const ox = (S - dw) / 2, oy = (S - dh) / 2;
  const r2 = (S / 2) * (S / 2);
  for (let y = 0; y < S; y++) {
    for (let x = 0; x < S; x++) {
      const o = (y * S + x) * 4;
      const cx = x + 0.5 - S / 2, cy = y + 0.5 - S / 2;
      if (cx * cx + cy * cy > r2) { out[o] = out[o + 1] = out[o + 2] = 0; out[o + 3] = 255; continue; }
      const fx = (x + 0.5 - ox) / scale - 0.5, fy = (y + 0.5 - oy) / scale - 0.5;
      if (fx < -0.5 || fy < -0.5 || fx > sw - 0.5 || fy > sh - 0.5) { out[o] = out[o + 1] = out[o + 2] = 0; out[o + 3] = 255; continue; }
      const x0 = Math.max(0, Math.min(sw - 1, Math.floor(fx))), y0 = Math.max(0, Math.min(sh - 1, Math.floor(fy)));
      const x1 = Math.min(sw - 1, x0 + 1), y1 = Math.min(sh - 1, y0 + 1);
      const tx = Math.max(0, Math.min(1, fx - x0)), ty = Math.max(0, Math.min(1, fy - y0));
      const i00 = (y0 * sw + x0) * 4, i10 = (y0 * sw + x1) * 4, i01 = (y1 * sw + x0) * 4, i11 = (y1 * sw + x1) * 4;
      for (let c = 0; c < 3; c++) {
        const a = src[i00 + c] * (1 - tx) + src[i10 + c] * tx;
        const b = src[i01 + c] * (1 - tx) + src[i11 + c] * tx;
        out[o + c] = a * (1 - ty) + b * ty;
      }
      out[o + 3] = 255;
    }
  }
}

// Decode every frame of a GIF into full composited RGBA canvases (handles disposal)
function* compositeFrames(buf) {
  const gif = parseGIF(buf);
  const frames = decompressFrames(gif, true);
  const W = gif.lsd.width, H = gif.lsd.height;
  const canvas = new Uint8ClampedArray(W * H * 4);  // transparent black
  for (let i = 0; i < frames.length; i++) {
    const f = frames[i];
    const { left, top, width, height } = f.dims;
    const snapshot = f.disposalType === 3 ? canvas.slice() : null;
    for (let y = 0; y < height; y++) {
      const cy = top + y;
      if (cy < 0 || cy >= H) continue;
      for (let x = 0; x < width; x++) {
        const cx = left + x;
        if (cx < 0 || cx >= W) continue;
        const p = (y * width + x) * 4;
        if (f.patch[p + 3] === 0) continue;  // transparent pixel keeps what's underneath
        const o = (cy * W + cx) * 4;
        canvas[o] = f.patch[p]; canvas[o + 1] = f.patch[p + 1]; canvas[o + 2] = f.patch[p + 2]; canvas[o + 3] = 255;
      }
    }
    yield { rgba: canvas, width: W, height: H, delay: f.delay || 100, index: i, count: frames.length };
    if (f.disposalType === 2) {
      for (let y = top; y < top + height && y < H; y++)
        canvas.fill(0, (y * W + left) * 4, (y * W + Math.min(W, left + width)) * 4);
    } else if (snapshot) {
      canvas.set(snapshot);
    }
  }
}

function encode(outFrames, colors) {
  const enc = GIFEncoder();
  outFrames.forEach((f, i) => {
    const palette = quantize(f.rgba, colors);
    const index = applyPalette(f.rgba, palette);
    enc.writeFrame(index, SIZE, SIZE, { palette, delay: f.delay, repeat: i === 0 ? 0 : undefined });
  });
  enc.finish();
  return enc.bytes();
}

/**
 * @param {ArrayBuffer} buf  GIF file
 * @param {object} opt  { fit: 'cover'|'contain', maxBytes, onProgress(text) }
 * @returns {Uint8Array} 240x240 GIF bytes
 */
export function convertGif(buf, opt = {}) {
  const fit = opt.fit || 'cover';
  const maxBytes = opt.maxBytes || 600 * 1024;
  const progress = opt.onProgress || (() => {});

  // Try progressively smaller settings until the file fits on the device
  const attempts = [
    { maxFrames: 48, colors: 128 },
    { maxFrames: 36, colors: 64 },
    { maxFrames: 24, colors: 64 },
    { maxFrames: 16, colors: 32 },
    { maxFrames: 10, colors: 32 },
  ];
  let last = null;
  for (const a of attempts) {
    progress(`Resizing (${a.maxFrames} frames max, ${a.colors} colours)...`);
    const out = [];
    let step = 1, pendingDelay = 0;
    for (const fr of compositeFrames(buf)) {
      if (fr.index === 0) step = Math.max(1, Math.ceil(fr.count / a.maxFrames));
      pendingDelay += fr.delay;
      if (fr.index % step === 0) {
        const rgba = new Uint8ClampedArray(SIZE * SIZE * 4);
        render(fr.rgba, fr.width, fr.height, fit, rgba);
        out.push({ rgba, delay: 0 });
      }
      // a kept frame stays on screen for the time of the frames it replaces
      if ((fr.index + 1) % step === 0 || fr.index === fr.count - 1) {
        if (out.length) out[out.length - 1].delay = Math.max(20, pendingDelay);
        pendingDelay = 0;
      }
    }
    progress('Encoding...');
    last = encode(out, a.colors);
    if (last.length <= maxBytes) return last;
  }
  throw new Error(`Still too big after shrinking (${Math.round(last.length / 1024)} KB). Try a shorter GIF.`);
}

/** Still image (RGBA from a canvas) -> single-frame 240x240 GIF */
export function convertStill(rgba, width, height, fit = 'cover') {
  const out = new Uint8ClampedArray(SIZE * SIZE * 4);
  render(rgba, width, height, fit, out);
  return encode([{ rgba: out, delay: 1000 }], 256);
}
