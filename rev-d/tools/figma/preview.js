// Turn a generated .bin back into a PNG to eyeball it. Usage: node preview.js <name> <w> <h> <rgb565|rgb565a8|a8> <out.png>
const fs = require('fs'), zlib = require('zlib'), path = require('path');
const [name, W, H, fmt, out] = process.argv.slice(2); const w = +W, h = +H;
const d = fs.readFileSync(path.join(__dirname, '../../app/assets/generated/images', name + '.bin'));
const raw = Buffer.alloc((w * 4 + 1) * h);
for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
  const o = y * (w * 4 + 1) + 1 + x * 4, i = y * w + x;
  if (fmt === 'a8') { raw[o] = raw[o + 1] = raw[o + 2] = 0; raw[o + 3] = d[i]; continue; }
  const c = d.readUInt16LE(i * 2);
  raw[o] = ((c >> 11) & 31) * 255 / 31; raw[o + 1] = ((c >> 5) & 63) * 255 / 63; raw[o + 2] = (c & 31) * 255 / 31;
  raw[o + 3] = fmt === 'rgb565a8' ? d[w * h * 2 + i] : 255;
}
const crc = (b) => { let c, t = []; for (let n = 0; n < 256; n++) { c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; t[n] = c >>> 0; }
  c = 0xffffffff; for (const x of b) c = t[(c ^ x) & 255] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; };
const chunk = (type, data) => { const l = Buffer.alloc(4); l.writeUInt32BE(data.length); const td = Buffer.concat([Buffer.from(type), data]);
  const c = Buffer.alloc(4); c.writeUInt32BE(crc(td)); return Buffer.concat([l, td, c]); };
const ihdr = Buffer.alloc(13); ihdr.writeUInt32BE(w, 0); ihdr.writeUInt32BE(h, 4); ihdr[8] = 8; ihdr[9] = 6;
fs.writeFileSync(out, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ihdr), chunk('IDAT', zlib.deflateSync(raw)), chunk('IEND', Buffer.alloc(0))]));
