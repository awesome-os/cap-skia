/**
 * @file native/skia_abi_shard.c
 * @description Freestanding C11 shared-library ABI shard and RGBA8 software
 * framebuffer rasterizer for io.github.awesome-os.cap-skia (schemaVersion 1).
 *
 * Exports deterministic C ABI entrypoints matching manifest.json:
 *   - awesome_skia_abi_version()
 *   - awesome_skia_surface_stride(width, bpp)
 *   - awesome_skia_blend_rgba8(dst, src)
 *
 * Exports freestanding RGBA8 software rasterizer entrypoints:
 *   - awesome_skia_clear_rgba8(buf, stride, width, height, color)
 *   - awesome_skia_fill_rect_rgba8(buf, stride, width, height, x, y, w, h, color)
 *   - awesome_skia_fill_rounded_rect_rgba8(buf, stride, width, height, x, y, w, h, radius, color)
 *   - awesome_skia_stroke_rect_rgba8(buf, stride, width, height, x, y, w, h, thickness, color)
 *   - awesome_skia_draw_line_rgba8(buf, stride, width, height, x0, y0, x1, y1, color)
 */
#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32)
#define AWESOME_SKIA_EXPORT __declspec(dllexport)
#elif defined(__GNUC__) || defined(__clang__)
#define AWESOME_SKIA_EXPORT __attribute__((visibility("default")))
#else
#define AWESOME_SKIA_EXPORT
#endif

/** Matches manifest.json schemaVersion (1) and native-abi isolation. */
#define AWESOME_SKIA_ABI_VERSION 1u

/** 64-byte scanline alignment for Vulkan/Graphite GPU surface uploads. */
#define AWESOME_SKIA_STRIDE_ALIGN 64u

AWESOME_SKIA_EXPORT uint32_t awesome_skia_abi_version(void) {
  return AWESOME_SKIA_ABI_VERSION;
}

/**
 * Computes the 64-byte aligned scanline stride in bytes for a Skia surface.
 * Returns 0 on empty dimensions or 32-bit overflow.
 */
AWESOME_SKIA_EXPORT uint32_t awesome_skia_surface_stride(uint32_t width, uint32_t bpp) {
  if (width == 0u || bpp == 0u) {
    return 0u;
  }
  uint64_t raw = (uint64_t)width * (uint64_t)bpp;
  uint64_t aligned = (raw + (uint64_t)(AWESOME_SKIA_STRIDE_ALIGN - 1u)) &
                     ~(uint64_t)(AWESOME_SKIA_STRIDE_ALIGN - 1u);
  if (aligned > 0xFFFFFFFFull) {
    return 0u;
  }
  return (uint32_t)aligned;
}

/**
 * Porter-Duff SrcOver alpha compositing on packed little-endian RGBA8 pixels
 * (bits [7:0]=R, [15:8]=G, [23:16]=B, [31:24]=A).
 */
AWESOME_SKIA_EXPORT uint32_t awesome_skia_blend_rgba8(uint32_t dst, uint32_t src) {
  uint32_t sr = src & 0xFFu;
  uint32_t sg = (src >> 8u) & 0xFFu;
  uint32_t sb = (src >> 16u) & 0xFFu;
  uint32_t sa = (src >> 24u) & 0xFFu;

  if (sa == 255u) {
    return src;
  }
  if (sa == 0u) {
    return dst;
  }

  uint32_t dr = dst & 0xFFu;
  uint32_t dg = (dst >> 8u) & 0xFFu;
  uint32_t db = (dst >> 16u) & 0xFFu;
  uint32_t da = (dst >> 24u) & 0xFFu;

  uint32_t inv_sa = 255u - sa;
  uint32_t out_r = (sr * sa + dr * inv_sa + 127u) / 255u;
  uint32_t out_g = (sg * sa + dg * inv_sa + 127u) / 255u;
  uint32_t out_b = (sb * sa + db * inv_sa + 127u) / 255u;
  uint32_t out_a = sa + ((da * inv_sa + 127u) / 255u);

  return (out_r & 0xFFu) |
         ((out_g & 0xFFu) << 8u) |
         ((out_b & 0xFFu) << 16u) |
         ((out_a & 0xFFu) << 24u);
}

/* =========================================================================
 * Freestanding RGBA8 Software Framebuffer Rasterizer
 * ========================================================================= */

static int skia_buf_valid(const uint8_t* buf,
                          uint32_t stride,
                          uint32_t width,
                          uint32_t height) {
  if (buf == NULL || width == 0u || height == 0u) {
    return 0;
  }
  return (uint64_t)stride >= (uint64_t)width * 4ull;
}

static uint32_t skia_read_u32le(const uint8_t* p) {
  return (uint32_t)p[0] |
         ((uint32_t)p[1] << 8u) |
         ((uint32_t)p[2] << 16u) |
         ((uint32_t)p[3] << 24u);
}

static void skia_write_u32le(uint8_t* p, uint32_t v) {
  p[0] = (uint8_t)(v & 0xFFu);
  p[1] = (uint8_t)((v >> 8u) & 0xFFu);
  p[2] = (uint8_t)((v >> 16u) & 0xFFu);
  p[3] = (uint8_t)((v >> 24u) & 0xFFu);
}

static void skia_blend_pixel(uint8_t* buf,
                             uint32_t stride,
                             uint32_t px,
                             uint32_t py,
                             uint32_t color) {
  uint8_t* p = buf + (size_t)py * (size_t)stride + (size_t)px * 4u;
  uint32_t dst = skia_read_u32le(p);
  skia_write_u32le(p, awesome_skia_blend_rgba8(dst, color));
}

static uint32_t skia_scale_alpha(uint32_t color, uint32_t cov255) {
  if (cov255 >= 255u) {
    return color;
  }
  if (cov255 == 0u) {
    return 0u;
  }
  uint32_t sa = (color >> 24u) & 0xFFu;
  uint32_t out_a = (sa * cov255 + 127u) / 255u;
  return (color & 0x00FFFFFFu) | (out_a << 24u);
}

static uint64_t skia_isqrt_u64(uint64_t n) {
  uint64_t res = 0u;
  uint64_t bit = 1ull << 62u;
  while (bit > n) {
    bit >>= 2u;
  }
  while (bit != 0u) {
    if (n >= res + bit) {
      n -= res + bit;
      res = (res >> 1u) + bit;
    } else {
      res >>= 1u;
    }
    bit >>= 2u;
  }
  return res;
}

/**
 * Fills the entire width x height RGBA8 framebuffer with color.
 */
AWESOME_SKIA_EXPORT void awesome_skia_clear_rgba8(uint8_t* buf,
                                                  uint32_t stride,
                                                  uint32_t width,
                                                  uint32_t height,
                                                  uint32_t color) {
  if (!skia_buf_valid(buf, stride, width, height)) {
    return;
  }
  for (uint32_t py = 0u; py < height; ++py) {
    uint8_t* row = buf + (size_t)py * (size_t)stride;
    for (uint32_t px = 0u; px < width; ++px) {
      skia_write_u32le(row + (size_t)px * 4u, color);
    }
  }
}

/**
 * Fills a clipped axis-aligned rectangle [x, x+w) x [y, y+h) using SrcOver blending.
 */
AWESOME_SKIA_EXPORT void awesome_skia_fill_rect_rgba8(uint8_t* buf,
                                                      uint32_t stride,
                                                      uint32_t width,
                                                      uint32_t height,
                                                      int32_t x,
                                                      int32_t y,
                                                      int32_t w,
                                                      int32_t h,
                                                      uint32_t color) {
  if (!skia_buf_valid(buf, stride, width, height) || w <= 0 || h <= 0) {
    return;
  }
  if ((color >> 24u) == 0u) {
    return;
  }

  int64_t x0 = (int64_t)x;
  int64_t y0 = (int64_t)y;
  int64_t x1 = x0 + (int64_t)w;
  int64_t y1 = y0 + (int64_t)h;

  if (x0 < 0) x0 = 0;
  if (y0 < 0) y0 = 0;
  if (x1 > (int64_t)width) x1 = (int64_t)width;
  if (y1 > (int64_t)height) y1 = (int64_t)height;

  if (x0 >= x1 || y0 >= y1) {
    return;
  }

  for (int64_t py = y0; py < y1; ++py) {
    for (int64_t px = x0; px < x1; ++px) {
      skia_blend_pixel(buf, stride, (uint32_t)px, (uint32_t)py, color);
    }
  }
}

/**
 * Fills a clipped rounded rectangle with anti-aliased corner coverage using
 * integer SDF math (1/256 px fixed-point, no libm) and SrcOver blending.
 */
AWESOME_SKIA_EXPORT void awesome_skia_fill_rounded_rect_rgba8(uint8_t* buf,
                                                              uint32_t stride,
                                                              uint32_t width,
                                                              uint32_t height,
                                                              int32_t x,
                                                              int32_t y,
                                                              int32_t w,
                                                              int32_t h,
                                                              int32_t radius,
                                                              uint32_t color) {
  if (!skia_buf_valid(buf, stride, width, height) || w <= 0 || h <= 0) {
    return;
  }
  if ((color >> 24u) == 0u) {
    return;
  }

  int32_t r = radius;
  if (r < 0) r = 0;
  int32_t max_r = (w < h ? w : h) / 2;
  if (r > max_r) r = max_r;

  if (r == 0) {
    awesome_skia_fill_rect_rgba8(buf, stride, width, height, x, y, w, h, color);
    return;
  }

  int64_t x0 = (int64_t)x;
  int64_t y0 = (int64_t)y;
  int64_t x1 = x0 + (int64_t)w;
  int64_t y1 = y0 + (int64_t)h;

  int64_t cx0 = x0 < 0 ? 0 : x0;
  int64_t cy0 = y0 < 0 ? 0 : y0;
  int64_t cx1 = x1 > (int64_t)width ? (int64_t)width : x1;
  int64_t cy1 = y1 > (int64_t)height ? (int64_t)height : y1;

  if (cx0 >= cx1 || cy0 >= cy1) {
    return;
  }

  /* Work in half-pixel coordinates so pixel centers (px + 0.5, py + 0.5) are exact integers. */
  int64_t inner_x0 = (x0 + (int64_t)r) * 2;
  int64_t inner_x1 = (x1 - (int64_t)r) * 2;
  int64_t inner_y0 = (y0 + (int64_t)r) * 2;
  int64_t inner_y1 = (y1 - (int64_t)r) * 2;

  int use_fp256 = (r <= 0x7FFFFF);
  uint64_t r_fp = (uint64_t)r * 256u;
  uint64_t r_half = (uint64_t)r * 2u;

  for (int64_t py = cy0; py < cy1; ++py) {
    int64_t py2 = py * 2 + 1;
    uint64_t qy = 0u;
    if (py2 < inner_y0) {
      qy = (uint64_t)(inner_y0 - py2);
    } else if (py2 > inner_y1) {
      qy = (uint64_t)(py2 - inner_y1);
    }

    for (int64_t px = cx0; px < cx1; ++px) {
      int64_t px2 = px * 2 + 1;
      uint64_t qx = 0u;
      if (px2 < inner_x0) {
        qx = (uint64_t)(inner_x0 - px2);
      } else if (px2 > inner_x1) {
        qx = (uint64_t)(px2 - inner_x1);
      }

      if (qx == 0u || qy == 0u) {
        skia_blend_pixel(buf, stride, (uint32_t)px, (uint32_t)py, color);
        continue;
      }

      if (qx >= r_half + 1u || qy >= r_half + 1u) {
        continue;
      }

      uint32_t cov = 0u;
      if (use_fp256) {
        /* 1 half-pixel = 128 units (1 pixel = 256 units). */
        uint64_t sx = qx * 128u;
        uint64_t sy = qy * 128u;
        uint64_t dist = skia_isqrt_u64(sx * sx + sy * sy);
        if (dist <= r_fp - 128u) {
          cov = 255u;
        } else if (dist < r_fp + 128u) {
          uint64_t diff = (r_fp + 128u) - dist;
          cov = diff >= 255u ? 255u : (uint32_t)diff;
        }
      } else {
        uint64_t dist2 = qx * qx + qy * qy;
        uint64_t r2 = r_half * r_half;
        if (dist2 <= r2) {
          cov = 255u;
        }
      }

      if (cov > 0u) {
        uint32_t c = (cov == 255u) ? color : skia_scale_alpha(color, cov);
        skia_blend_pixel(buf, stride, (uint32_t)px, (uint32_t)py, c);
      }
    }
  }
}

/**
 * Draws an inset rectangular border of the given thickness using four
 * non-overlapping filled rectangles (no corner double-blending).
 */
AWESOME_SKIA_EXPORT void awesome_skia_stroke_rect_rgba8(uint8_t* buf,
                                                        uint32_t stride,
                                                        uint32_t width,
                                                        uint32_t height,
                                                        int32_t x,
                                                        int32_t y,
                                                        int32_t w,
                                                        int32_t h,
                                                        int32_t thickness,
                                                        uint32_t color) {
  if (!skia_buf_valid(buf, stride, width, height) ||
      w <= 0 || h <= 0 || thickness <= 0) {
    return;
  }
  if ((color >> 24u) == 0u) {
    return;
  }

  if ((int64_t)thickness * 2 >= (int64_t)w || (int64_t)thickness * 2 >= (int64_t)h) {
    awesome_skia_fill_rect_rgba8(buf, stride, width, height, x, y, w, h, color);
    return;
  }

  /* Top and bottom edges span full width. */
  awesome_skia_fill_rect_rgba8(buf, stride, width, height, x, y, w, thickness, color);
  awesome_skia_fill_rect_rgba8(
      buf, stride, width, height, x, y + h - thickness, w, thickness, color);

  /* Left and right edges cover only the interior height between top and bottom. */
  int32_t inner_h = h - thickness * 2;
  if (inner_h > 0) {
    awesome_skia_fill_rect_rgba8(
        buf, stride, width, height, x, y + thickness, thickness, inner_h, color);
    awesome_skia_fill_rect_rgba8(buf,
                                 stride,
                                 width,
                                 height,
                                 x + w - thickness,
                                 y + thickness,
                                 thickness,
                                 inner_h,
                                 color);
  }
}

/**
 * Draws a 1px line from (x0, y0) to (x1, y1) using Bresenham's integer
 * algorithm with bounds checking and SrcOver alpha blending.
 */
AWESOME_SKIA_EXPORT void awesome_skia_draw_line_rgba8(uint8_t* buf,
                                                      uint32_t stride,
                                                      uint32_t width,
                                                      uint32_t height,
                                                      int32_t x0,
                                                      int32_t y0,
                                                      int32_t x1,
                                                      int32_t y1,
                                                      uint32_t color) {
  if (!skia_buf_valid(buf, stride, width, height)) {
    return;
  }
  if ((color >> 24u) == 0u) {
    return;
  }

  int64_t cx = (int64_t)x0;
  int64_t cy = (int64_t)y0;
  int64_t ex = (int64_t)x1;
  int64_t ey = (int64_t)y1;

  int64_t dx = ex >= cx ? (ex - cx) : (cx - ex);
  int64_t dy = ey >= cy ? (ey - cy) : (cy - ey);
  int64_t sx = cx < ex ? 1 : -1;
  int64_t sy = cy < ey ? 1 : -1;
  int64_t err = dx - dy;

  for (;;) {
    if (cx >= 0 && cy >= 0 &&
        (uint64_t)cx < (uint64_t)width &&
        (uint64_t)cy < (uint64_t)height) {
      skia_blend_pixel(buf, stride, (uint32_t)cx, (uint32_t)cy, color);
    }
    if (cx == ex && cy == ey) {
      break;
    }
    int64_t e2 = err * 2;
    if (e2 > -dy) {
      err -= dy;
      cx += sx;
    }
    if (e2 < dx) {
      err += dx;
      cy += sy;
    }
  }
}
