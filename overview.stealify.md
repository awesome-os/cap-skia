# Sovereign Notebook: `@awesome-os/cap-skia`

| Field | Value |
| --- | --- |
| **URN** | `urn:b8g:nb:awesome-os/cap-skia` |
| **Package** | `@awesome-os/cap-skia` |
| **Capability ID** | `io.github.awesome-os.cap-skia` |
| **SemVer-Triplet** | `0.0.0-t4beeec2f.fc0c2bc9.6a8634da.0` |
| **Commit** | `fcfb736` |
| **Default Profile** | `x86_64-v3-b8g_v1@dispatch` |
| **Companion Script** | [`overview.stealify.ts`](./overview.stealify.ts) |

This notebook is **100% standalone** (zero external imports from `infra`, zero npm dependencies). Run the executable counterpart directly:

```sh
node overview.stealify.ts
```

## 1. Shared-Component Skia Capability

- Isolation: `native-abi` (`zone: runtime`, `plane: drivers`).
- Shared libraries: `libskia.so`, `libskparagraph.so`, `libskshaper.so` built once with `is_component_build = true` (Graphite + Vulkan).
- Reused by `cap-chromium-content`, the Osmium compositor, and ChromeOS/Ash extensions.
- Provides: `skia.shared`, `skia.surface`, `skia.graphite`, `skia.gnArgs`.

## 2. Native C11 ABI Shard (8 Exports)

Implemented in [`native/skia_abi_shard.c`](./native/skia_abi_shard.c) with 64-byte scanline alignment (`AWESOME_SKIA_STRIDE_ALIGN = 64`):

- **ABI core (3 exports):**
  - `awesome_skia_abi_version()`
  - `awesome_skia_surface_stride(width, bpp)`
  - `awesome_skia_blend_rgba8(dst, src)` — Porter-Duff SrcOver RGBA8 compositing
- **Freestanding RGBA8 software rasterizer (5 exports):**
  - `awesome_skia_clear_rgba8(buf, stride, width, height, color)`
  - `awesome_skia_fill_rect_rgba8(buf, stride, width, height, x, y, w, h, color)`
  - `awesome_skia_fill_rounded_rect_rgba8(buf, stride, width, height, x, y, w, h, radius, color)` — integer SDF anti-aliased corners (no `libm`)
  - `awesome_skia_stroke_rect_rgba8(buf, stride, width, height, x, y, w, h, thickness, color)` — non-overlapping inset border
  - `awesome_skia_draw_line_rgba8(buf, stride, width, height, x0, y0, x1, y1, color)` — Bresenham integer line

## 3. Public Exports

- `.` — `./src/index.mts`
- `./capability` — `./src/capability.mts`

## 4. Verification

```sh
npm test
```

Runs `node --test tests/cap-skia.test.mts`.
