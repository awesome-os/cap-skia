/**
 * @file native/skia_render_cli.c
 * @description Minimal C11 stdin-driven CLI runner that links against
 * dist/skia_abi_shard.lib (skia_abi_shard.dll) and executes RGBA8 software
 * rasterizer commands into a 64-byte stride-aligned framebuffer.
 *
 * Line-based ASCII protocol on stdin:
 *   INIT <w> <h>
 *   CLEAR <color_u32>
 *   FILL_RECT <x> <y> <w> <h> <color_u32>
 *   FILL_ROUNDED_RECT <x> <y> <w> <h> <r> <color_u32>
 *   STROKE_RECT <x> <y> <w> <h> <thickness> <color_u32>
 *   LINE <x0> <y0> <x1> <y1> <color_u32>
 *   DUMP <output_raw_rgba_path>
 */
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#define AWESOME_SKIA_IMPORT __declspec(dllimport)
#else
#define AWESOME_SKIA_IMPORT
#endif

AWESOME_SKIA_IMPORT uint32_t awesome_skia_surface_stride(uint32_t width, uint32_t bpp);
AWESOME_SKIA_IMPORT void awesome_skia_clear_rgba8(uint8_t* buf,
                                                  uint32_t stride,
                                                  uint32_t width,
                                                  uint32_t height,
                                                  uint32_t color);
AWESOME_SKIA_IMPORT void awesome_skia_fill_rect_rgba8(uint8_t* buf,
                                                      uint32_t stride,
                                                      uint32_t width,
                                                      uint32_t height,
                                                      int32_t x,
                                                      int32_t y,
                                                      int32_t w,
                                                      int32_t h,
                                                      uint32_t color);
AWESOME_SKIA_IMPORT void awesome_skia_fill_rounded_rect_rgba8(uint8_t* buf,
                                                              uint32_t stride,
                                                              uint32_t width,
                                                              uint32_t height,
                                                              int32_t x,
                                                              int32_t y,
                                                              int32_t w,
                                                              int32_t h,
                                                              int32_t radius,
                                                              uint32_t color);
AWESOME_SKIA_IMPORT void awesome_skia_stroke_rect_rgba8(uint8_t* buf,
                                                        uint32_t stride,
                                                        uint32_t width,
                                                        uint32_t height,
                                                        int32_t x,
                                                        int32_t y,
                                                        int32_t w,
                                                        int32_t h,
                                                        int32_t thickness,
                                                        uint32_t color);
AWESOME_SKIA_IMPORT void awesome_skia_draw_line_rgba8(uint8_t* buf,
                                                      uint32_t stride,
                                                      uint32_t width,
                                                      uint32_t height,
                                                      int32_t x0,
                                                      int32_t y0,
                                                      int32_t x1,
                                                      int32_t y1,
                                                      uint32_t color);

static void trim_eol(char* line) {
  size_t len = strlen(line);
  while (len > 0u && (line[len - 1u] == '\n' || line[len - 1u] == '\r')) {
    line[len - 1u] = '\0';
    len--;
  }
}

static char* next_token(char** cursor) {
  char* p = *cursor;
  while (*p == ' ' || *p == '\t') {
    p++;
  }
  if (*p == '\0') {
    *cursor = p;
    return NULL;
  }
  char* start = p;
  while (*p != '\0' && *p != ' ' && *p != '\t') {
    p++;
  }
  if (*p != '\0') {
    *p = '\0';
    p++;
  }
  *cursor = p;
  return start;
}

static int parse_u32(char** cursor, uint32_t* out) {
  char* tok = next_token(cursor);
  if (tok == NULL || tok[0] == '-') {
    return 0;
  }
  char* end = NULL;
  errno = 0;
  unsigned long val = strtoul(tok, &end, 0);
  if (errno != 0 || end == tok || *end != '\0' || val > 0xFFFFFFFFul) {
    return 0;
  }
  *out = (uint32_t)val;
  return 1;
}

static int parse_i32(char** cursor, int32_t* out) {
  char* tok = next_token(cursor);
  if (tok == NULL) {
    return 0;
  }
  char* end = NULL;
  errno = 0;
  long long val = strtoll(tok, &end, 0);
  if (errno != 0 || end == tok || *end != '\0' || val < INT32_MIN || val > INT32_MAX) {
    return 0;
  }
  *out = (int32_t)val;
  return 1;
}

int main(void) {
  uint8_t* buf = NULL;
  uint32_t width = 0u;
  uint32_t height = 0u;
  uint32_t stride = 0u;
  size_t buf_size = 0u;

  char line[4096];
  size_t line_no = 0u;

  while (fgets(line, (int)sizeof(line), stdin) != NULL) {
    line_no++;
    trim_eol(line);

    char* cursor = line;
    char* cmd = next_token(&cursor);
    if (cmd == NULL || cmd[0] == '#') {
      continue;
    }

    if (strcmp(cmd, "INIT") == 0) {
      uint32_t w = 0u;
      uint32_t h = 0u;
      if (!parse_u32(&cursor, &w) || !parse_u32(&cursor, &h) ||
          w == 0u || h == 0u || w > 16384u || h > 16384u) {
        fprintf(stderr, "line %zu: invalid INIT arguments\n", line_no);
        free(buf);
        return 1;
      }
      uint32_t new_stride = awesome_skia_surface_stride(w, 4u);
      if (new_stride == 0u) {
        fprintf(stderr, "line %zu: awesome_skia_surface_stride failed\n", line_no);
        free(buf);
        return 1;
      }
      size_t new_size = (size_t)new_stride * (size_t)h;
      if (new_stride != 0u && new_size / (size_t)new_stride != (size_t)h) {
        fprintf(stderr, "line %zu: framebuffer size overflow\n", line_no);
        free(buf);
        return 1;
      }
      uint8_t* new_buf = (uint8_t*)calloc(new_size, 1u);
      if (new_buf == NULL) {
        fprintf(stderr, "line %zu: out of memory allocating %zu bytes\n", line_no, new_size);
        free(buf);
        return 1;
      }
      free(buf);
      buf = new_buf;
      width = w;
      height = h;
      stride = new_stride;
      buf_size = new_size;
    } else if (strcmp(cmd, "CLEAR") == 0) {
      uint32_t color = 0u;
      if (buf == NULL || !parse_u32(&cursor, &color)) {
        fprintf(stderr, "line %zu: invalid CLEAR command\n", line_no);
        free(buf);
        return 1;
      }
      awesome_skia_clear_rgba8(buf, stride, width, height, color);
    } else if (strcmp(cmd, "FILL_RECT") == 0) {
      int32_t x = 0, y = 0, w = 0, h = 0;
      uint32_t color = 0u;
      if (buf == NULL ||
          !parse_i32(&cursor, &x) || !parse_i32(&cursor, &y) ||
          !parse_i32(&cursor, &w) || !parse_i32(&cursor, &h) ||
          !parse_u32(&cursor, &color)) {
        fprintf(stderr, "line %zu: invalid FILL_RECT command\n", line_no);
        free(buf);
        return 1;
      }
      awesome_skia_fill_rect_rgba8(buf, stride, width, height, x, y, w, h, color);
    } else if (strcmp(cmd, "FILL_ROUNDED_RECT") == 0) {
      int32_t x = 0, y = 0, w = 0, h = 0, r = 0;
      uint32_t color = 0u;
      if (buf == NULL ||
          !parse_i32(&cursor, &x) || !parse_i32(&cursor, &y) ||
          !parse_i32(&cursor, &w) || !parse_i32(&cursor, &h) ||
          !parse_i32(&cursor, &r) || !parse_u32(&cursor, &color)) {
        fprintf(stderr, "line %zu: invalid FILL_ROUNDED_RECT command\n", line_no);
        free(buf);
        return 1;
      }
      awesome_skia_fill_rounded_rect_rgba8(buf, stride, width, height, x, y, w, h, r, color);
    } else if (strcmp(cmd, "STROKE_RECT") == 0) {
      int32_t x = 0, y = 0, w = 0, h = 0, thickness = 0;
      uint32_t color = 0u;
      if (buf == NULL ||
          !parse_i32(&cursor, &x) || !parse_i32(&cursor, &y) ||
          !parse_i32(&cursor, &w) || !parse_i32(&cursor, &h) ||
          !parse_i32(&cursor, &thickness) || !parse_u32(&cursor, &color)) {
        fprintf(stderr, "line %zu: invalid STROKE_RECT command\n", line_no);
        free(buf);
        return 1;
      }
      awesome_skia_stroke_rect_rgba8(buf, stride, width, height, x, y, w, h, thickness, color);
    } else if (strcmp(cmd, "LINE") == 0) {
      int32_t x0 = 0, y0 = 0, x1 = 0, y1 = 0;
      uint32_t color = 0u;
      if (buf == NULL ||
          !parse_i32(&cursor, &x0) || !parse_i32(&cursor, &y0) ||
          !parse_i32(&cursor, &x1) || !parse_i32(&cursor, &y1) ||
          !parse_u32(&cursor, &color)) {
        fprintf(stderr, "line %zu: invalid LINE command\n", line_no);
        free(buf);
        return 1;
      }
      awesome_skia_draw_line_rgba8(buf, stride, width, height, x0, y0, x1, y1, color);
    } else if (strcmp(cmd, "DUMP") == 0) {
      if (buf == NULL) {
        fprintf(stderr, "line %zu: DUMP before INIT\n", line_no);
        return 1;
      }
      while (*cursor == ' ' || *cursor == '\t') {
        cursor++;
      }
      if (*cursor == '\0') {
        fprintf(stderr, "line %zu: missing DUMP path\n", line_no);
        free(buf);
        return 1;
      }
      FILE* fp = NULL;
#if defined(_WIN32)
      if (fopen_s(&fp, cursor, "wb") != 0) {
        fp = NULL;
      }
#else
      fp = fopen(cursor, "wb");
#endif
      if (fp == NULL) {
        fprintf(stderr, "line %zu: failed to open '%s' for writing\n", line_no, cursor);
        free(buf);
        return 1;
      }
      size_t written = fwrite(buf, 1u, buf_size, fp);
      if (fclose(fp) != 0 || written != buf_size) {
        fprintf(stderr, "line %zu: short write to '%s'\n", line_no, cursor);
        free(buf);
        return 1;
      }
    } else {
      fprintf(stderr, "line %zu: unknown command '%s'\n", line_no, cmd);
      free(buf);
      return 1;
    }
  }

  free(buf);
  return 0;
}
