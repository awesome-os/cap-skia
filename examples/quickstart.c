/**
 * @file examples/quickstart.c
 * @description 30-second freestanding C11 quickstart for `awesome-os/cap-skia`.
 * Renders an anti-aliased rounded rect into an RGBA8 buffer using only
 * `skia_abi_shard` (zero libc, zero <math.h> required by the shard itself).
 *
 * Build & run (Windows):
 *   clang -std=c11 -O2 examples/quickstart.c dist/skia_abi_shard.lib -o dist/quickstart.exe
 *   ./dist/quickstart.exe
 *
 * Build & run (Linux):
 *   clang -std=c11 -O2 examples/quickstart.c dist/libawesome_skia_abi.so -Wl,-rpath,'$ORIGIN' -o dist/quickstart
 *   ./dist/quickstart
 */
#include <stdint.h>
#include <stdio.h>

#if defined(_WIN32)
#define SKIA_IMPORT __declspec(dllimport)
#else
#define SKIA_IMPORT
#endif

SKIA_IMPORT uint32_t awesome_skia_abi_version(void);
SKIA_IMPORT uint32_t awesome_skia_surface_stride(uint32_t width, uint32_t bpp);
SKIA_IMPORT void awesome_skia_clear_rgba8(uint8_t* buf, uint32_t stride, uint32_t w, uint32_t h, uint32_t color);
SKIA_IMPORT void awesome_skia_fill_rounded_rect_rgba8(uint8_t* buf, uint32_t stride, uint32_t w, uint32_t h, int32_t x, int32_t y, int32_t rw, int32_t rh, int32_t r, uint32_t color);

int main(void) {
  enum { W = 128, H = 64 };
  uint32_t stride = awesome_skia_surface_stride(W, 4);
  uint8_t buf[512 * H]; /* stride(128, 4) = 512 bytes (64B aligned) */

  awesome_skia_clear_rgba8(buf, stride, W, H, 0xFF140E0Au);
  awesome_skia_fill_rounded_rect_rgba8(buf, stride, W, H, 16, 12, 96, 40, 10, 0xFFF8BD38u);

  const uint8_t* center = buf + 32u * stride + 64u * 4u;
  printf("cap-skia quickstart OK | abi=%u stride=%u center=rgba(%u,%u,%u,%u)\n",
         awesome_skia_abi_version(), stride, center[0], center[1], center[2], center[3]);
  return 0;
}
