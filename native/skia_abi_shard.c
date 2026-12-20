/**
 * @file native/skia_abi_shard.c
 * @description Freestanding C11 ELF64 shared-library ABI shard for
 * io.github.awesome-os.cap-skia (schemaVersion 1).
 *
 * Exports deterministic C ABI entrypoints matching manifest.json:
 *   - awesome_skia_abi_version()
 *   - awesome_skia_surface_stride(width, bpp)
 *   - awesome_skia_blend_rgba8(dst, src)
 */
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
