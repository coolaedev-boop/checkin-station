// Render the SVGs listed in spec.json and write LVGL image data.
// Usage: node render_assets.js <build_dir/spec.json> <out_dir>
//
// out_dir/images/<name>.bin  raw pixel data, ready for lv_image_dsc_t.data
// out_dir/assets.h           extern lv_image_dsc_t img_<name>;
// out_dir/assets.c           the descriptors
// out_dir/assets.S           .incbin of every .bin (no 10 MB hex arrays to compile)
//
// RGB565 output is ordered-dithered (Bayer 8x8): soft edges and shadows would band in
// 16-bit color otherwise. Dithering here costs nothing on the device.
//
// An asset with "under" sits on top of that image (design/Background.jpg, the background
// already dithered as a dot pattern). Wherever the asset is fully transparent, the image's
// pixels are copied as they are: no second dither on top of the first. A portrait (720x1280)
// asset gets the same pattern stretched over the taller screen (see portraitPattern).
//
// An asset with "compress" is stored zlib-compressed (the full-screen backgrounds: about a
// tenth of the size) and listed in assets.h as a bess_packed_image_t; the app inflates the
// set for the current orientation into PSRAM (app/ui/Backgrounds.cpp).
const { Resvg } = require('@resvg/resvg-js');
const fs = require('fs');
const zlib = require('zlib');
const path = require('path');

const [specPath, outDir] = process.argv.slice(2);
const spec = JSON.parse(fs.readFileSync(specPath, 'utf8'));
fs.mkdirSync(path.join(outDir, 'images'), { recursive: true });

const BAYER = [0, 32, 8, 40, 2, 34, 10, 42, 48, 16, 56, 24, 50, 18, 58, 26, 12, 44, 4, 36, 14, 46, 6, 38,
  60, 28, 52, 20, 62, 30, 54, 22, 3, 35, 11, 43, 1, 33, 9, 41, 51, 19, 59, 27, 49, 17, 57, 25,
  15, 47, 7, 39, 13, 45, 5, 37, 63, 31, 55, 23, 61, 29, 53, 21];

function quant(v, levels, t) { return Math.min(levels, Math.floor((v * levels) / 255 + t)); }

function rgb565(r, g, b, x, y, dither) {
  const t = dither ? (BAYER[(y & 7) * 8 + (x & 7)] + 0.5) / 64 : 0.5;
  return (quant(r, 31, t) << 11) | (quant(g, 63, t) << 5) | quant(b, 31, t);
}

const CF = { rgb565: 'LV_COLOR_FORMAT_RGB565', rgb565a8: 'LV_COLOR_FORMAT_RGB565A8', a8: 'LV_COLOR_FORMAT_A8' };
const underCache = new Map();
function decodeImage(file, w, h) {   // decoded by resvg itself, drawn 1:1 so no pixel is resampled
  const b64 = fs.readFileSync(file).toString('base64');
  const mime = /\.png$/i.test(file) ? 'image/png' : 'image/jpeg';
  const svg = `<svg xmlns="http://www.w3.org/2000/svg" width="${w}" height="${h}">` +
    `<image href="data:${mime};base64,${b64}" x="0" y="0" width="${w}" height="${h}" image-rendering="optimizeSpeed"/></svg>`;
  return Buffer.from(new Resvg(svg, { background: 'rgba(0,0,0,0)', font: { loadSystemFonts: false } }).render().pixels);
}

// The pattern is an ordered dither of 2x2 px dots: 8x8 dots (16x16 px) repeat across a row,
// and each row's dot density follows the gradient down the screen. For a taller screen, each
// 2 px band of the portrait picture is copied from the landscape band at the same point of
// the gradient whose position in the 8-band cycle matches, so the dots keep their grid and
// every pixel is one of the original's.
function portraitPattern(src, sw, sh, w, h) {
  const out = Buffer.alloc(w * h * 4);
  const srcBands = sh / 2, bands = h / 2;
  for (let b = 0; b < bands; b++) {
    const target = ((b + 0.5) / bands) * srcBands - 0.5;
    let best = -1;
    for (let c = b % 8; c < srcBands; c += 8) if (best < 0 || Math.abs(c - target) < Math.abs(best - target)) best = c;
    for (let r = 0; r < 2; r++)
      for (let x = 0; x < w; x++) {
        const i = ((b * 2 + r) * w + x) * 4, j = ((best * 2 + r) * sw + (x % sw)) * 4;
        for (let k = 0; k < 4; k++) out[i + k] = src[j + k];
      }
  }
  return out;
}

function loadUnder(under, w, h) {
  const file = typeof under === 'string' ? under : under.file;
  const key = `${file}@${w}x${h}`;
  if (!underCache.has(key)) {
    if (w > h) underCache.set(key, decodeImage(file, w, h));
    else underCache.set(key, portraitPattern(decodeImage(file, h, w), h, w, w, h));   // landscape source
  }
  return underCache.get(key);
}

const decls = [];
const packed = [];
const descs = [];
const incbins = [];

for (const a of spec) {
  const img = new Resvg(fs.readFileSync(a.svg), { background: 'rgba(0,0,0,0)', font: { loadSystemFonts: false } }).render();
  let W = img.width, H = img.height;
  let px = Buffer.from(img.pixels);
  let x0 = 0, y0 = 0;
  if (a.crop) [x0, y0, W, H] = a.crop;
  const src = (x, y) => ((y + y0) * img.width + (x + x0)) * 4;

  // resvg hands back premultiplied pixels; undo that so RGB565A8 edges keep their color
  let premult = true;
  for (let i = 0; i < px.length; i += 4) if (px[i] > px[i + 3] || px[i + 1] > px[i + 3] || px[i + 2] > px[i + 3]) { premult = false; break; }
  if (premult) for (let i = 0; i < px.length; i += 4) {
    const al = px[i + 3];
    if (al && al < 255) for (let k = 0; k < 3; k++) px[i + k] = Math.min(255, Math.round((px[i + k] * 255) / al));
  }

  const under = a.under ? loadUnder(a.under, img.width, img.height) : null;

  let data, stride;
  if (a.format === 'a8') {
    stride = W;
    data = Buffer.alloc(W * H);
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) data[y * W + x] = px[src(x, y) + 3];
  } else {
    stride = W * 2;
    const color = Buffer.alloc(W * H * 2);
    const alpha = Buffer.alloc(W * H);
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
      const i = src(x, y);
      const al = px[i + 3];
      // opaque output: composite on the background image, or on white (the screens are white underneath)
      const back = (k) => (under ? under[i + k] : 255);
      const mix = (c, k) => (a.format === 'rgb565' ? Math.round((c * al + back(k) * (255 - al)) / 255) : c);
      const dither = !(under && al === 0);
      color.writeUInt16LE(rgb565(mix(px[i], 0), mix(px[i + 1], 1), mix(px[i + 2], 2), x + x0, y + y0, dither), (y * W + x) * 2);
      alpha[y * W + x] = al;
    }
    data = a.format === 'rgb565a8' ? Buffer.concat([color, alpha]) : color;
  }
  if (a.compress) {
    const z = zlib.deflateSync(data, { level: 9 });
    fs.writeFileSync(path.join(outDir, 'images', a.name + '.bin'), z);
    decls.push(`extern const bess_packed_image_t zimg_${a.name};   /* ${W}x${H} ${a.format}, zlib, Figma ${a.figma} */`);
    descs.push(`extern const uint8_t bess_asset_${a.name}[];
const bess_packed_image_t zimg_${a.name} = {
    .w = ${W}, .h = ${H}, .cf = ${CF[a.format]}, .stride = ${stride}, .size = ${data.length}, .zsize = ${z.length},
    .z = bess_asset_${a.name},
};`);
    packed.push(a.name);
    console.log(`${a.name.padEnd(18)} ${W}x${H} ${a.format} ${(data.length / 1024).toFixed(0)} KB -> ${(z.length / 1024).toFixed(0)} KB zlib`);
  } else {
    fs.writeFileSync(path.join(outDir, 'images', a.name + '.bin'), data);
    decls.push(`extern lv_image_dsc_t img_${a.name};   /* ${W}x${H} ${a.format}, Figma ${a.figma} */`);
    descs.push(`extern const uint8_t bess_asset_${a.name}[];
lv_image_dsc_t img_${a.name} = {
    .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = ${CF[a.format]}, .flags = 0, .w = ${W}, .h = ${H}, .stride = ${stride}},
    .data_size = ${data.length},
    .data = bess_asset_${a.name},
};`);
    console.log(`${a.name.padEnd(18)} ${W}x${H} ${a.format} ${(data.length / 1024).toFixed(0)} KB`);
  }
  incbins.push(a.name);
}

const banner = '/* Generated by rev-d/tools/figma/build.sh from the AVTF BESS OS Figma file. Do not edit. */\n';
fs.writeFileSync(path.join(outDir, 'assets.h'), `${banner}#pragma once
#include "lvgl.h"
#ifdef __cplusplus
extern "C" {
#endif
/* A zlib-compressed image: inflate size bytes, then describe them with w/h/cf/stride. */
typedef struct {
    uint16_t       w, h;
    uint8_t        cf;          /* lv_color_format_t */
    uint32_t       stride, size, zsize;
    const uint8_t *z;
} bess_packed_image_t;

${decls.join('\n')}
#ifdef __cplusplus
}
#endif
`);
fs.writeFileSync(path.join(outDir, 'assets.c'), `${banner}#include "assets.h"\n\n${descs.join('\n\n')}\n`);
// Layout numbers make_assets.py placed the art with (portrait tabs, gear, card): one source
const layoutPath = path.join(path.dirname(specPath), 'layout.json');
if (fs.existsSync(layoutPath)) {
  const layout = JSON.parse(fs.readFileSync(layoutPath, 'utf8'));
  fs.writeFileSync(path.join(outDir, 'layout.h'), `${banner}#pragma once
/* Where tools/figma/make_assets.py put the baked art; the UI places its live parts by these. */
${Object.entries(layout).map(([k, v]) => `#define ${k} ${v}`).join('\n')}
`);
}
const sym = (n) => `BESS_SYM(bess_asset_${n})`;
fs.writeFileSync(path.join(outDir, 'assets.S'), `${banner}/* Needs -I <this dir>/images so .incbin finds the files. */
#ifdef __APPLE__
#define BESS_SYM(n) _##n
    .section __TEXT,__const
#else
#define BESS_SYM(n) n
    .section .rodata.bess_assets, "a"
#endif
${incbins.map((n) => `    .globl ${sym(n)}\n    .p2align 6\n${sym(n)}:\n    .incbin "${n}.bin"`).join('\n')}
`);
