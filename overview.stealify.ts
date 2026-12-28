/**
 * @file overview.stealify.ts
 * @description Self-contained, zero-dependency sovereign notebook for `@awesome-os/cap-skia`.
 *
 * URN:     urn:b8g:nb:awesome-os/cap-skia
 * Triplet: 0.0.0-t4beeec2f.fc0c2bc9.6a8634da.0
 * Commit:  fcfb736
 *
 * Run directly with:
 *   node overview.stealify.ts
 */

export const NOTEBOOK_META = {
  urn: 'urn:b8g:nb:awesome-os/cap-skia',
  package: '@awesome-os/cap-skia',
  capabilityId: 'io.github.awesome-os.cap-skia',
  triplet: '0.0.0-t4beeec2f.fc0c2bc9.6a8634da.0',
  commit: 'fcfb736',
  abiVersion: 1,
  strideAlignBytes: 64,
  isolation: 'native-abi',
  zone: 'runtime',
  plane: 'drivers',
  defaultProfile: 'x86_64-v3-b8g_v1@dispatch',
  sharedLibraries: ['libskia.so', 'libskparagraph.so', 'libskshaper.so'],
} as const;

export const NATIVE_ABI_EXPORTS = [
  'awesome_skia_abi_version',
  'awesome_skia_surface_stride',
  'awesome_skia_blend_rgba8',
  'awesome_skia_clear_rgba8',
  'awesome_skia_fill_rect_rgba8',
  'awesome_skia_fill_rounded_rect_rgba8',
  'awesome_skia_stroke_rect_rgba8',
  'awesome_skia_draw_line_rgba8',
] as const;

export interface NotebookSummary {
  urn: string;
  triplet: string;
  commit: string;
  abiVersion: number;
  strideAlignBytes: number;
  sampleStride1080p: number;
  blendCheckRgbaHex: string;
  rasterizedNonZeroPixels: number;
  nativeExportCount: number;
  nativeExports: readonly string[];
  sharedLibraries: readonly string[];
  exports: readonly string[];
}

function surfaceStride(width: number, bpp: number): number {
  if (width <= 0 || bpp <= 0) return 0;
  const align = NOTEBOOK_META.strideAlignBytes;
  return (width * bpp + (align - 1)) & ~(align - 1);
}

function blendRgba8(dst: number, src: number): number {
  const sr = src & 0xff;
  const sg = (src >>> 8) & 0xff;
  const sb = (src >>> 16) & 0xff;
  const sa = (src >>> 24) & 0xff;
  if (sa === 255) return src >>> 0;
  if (sa === 0) return dst >>> 0;

  const dr = dst & 0xff;
  const dg = (dst >>> 8) & 0xff;
  const db = (dst >>> 16) & 0xff;
  const da = (dst >>> 24) & 0xff;
  const invSa = 255 - sa;

  const outR = Math.trunc((sr * sa + dr * invSa + 127) / 255);
  const outG = Math.trunc((sg * sa + dg * invSa + 127) / 255);
  const outB = Math.trunc((sb * sa + db * invSa + 127) / 255);
  const outA = sa + Math.trunc((da * invSa + 127) / 255);
  return ((outR & 0xff) | ((outG & 0xff) << 8) | ((outB & 0xff) << 16) | ((outA & 0xff) << 24)) >>> 0;
}

function runMiniRasterizerDemo(): { blended: number; nonZeroPixels: number } {
  const w = 8;
  const h = 8;
  const stride = surfaceStride(w, 4);
  const buf = new Uint8Array(stride * h);
  const view = new DataView(buf.buffer);

  // Fill a 4x4 translucent red rect over opaque black background.
  const bg = 0xff000000;
  const fg = 0x800000ff; // RGBA8 little-endian: R=255, G=0, B=0, A=128
  const blended = blendRgba8(bg, fg);

  let nonZeroPixels = 0;
  for (let y = 0; y < h; y++) {
    for (let x = 0; x < w; x++) {
      const color = x >= 2 && x < 6 && y >= 2 && y < 6 ? blended : bg;
      view.setUint32(y * stride + x * 4, color, true);
      if (color !== bg) nonZeroPixels++;
    }
  }
  return { blended, nonZeroPixels };
}

export function runNotebook(): NotebookSummary {
  const demo = runMiniRasterizerDemo();
  return {
    urn: NOTEBOOK_META.urn,
    triplet: NOTEBOOK_META.triplet,
    commit: NOTEBOOK_META.commit,
    abiVersion: NOTEBOOK_META.abiVersion,
    strideAlignBytes: NOTEBOOK_META.strideAlignBytes,
    sampleStride1080p: surfaceStride(1920, 4),
    blendCheckRgbaHex: `0x${demo.blended.toString(16).padStart(8, '0')}`,
    rasterizedNonZeroPixels: demo.nonZeroPixels,
    nativeExportCount: NATIVE_ABI_EXPORTS.length,
    nativeExports: NATIVE_ABI_EXPORTS,
    sharedLibraries: NOTEBOOK_META.sharedLibraries,
    exports: ['.', './capability'],
  };
}

const summary = runNotebook();
console.log(JSON.stringify(summary, null, 2));
