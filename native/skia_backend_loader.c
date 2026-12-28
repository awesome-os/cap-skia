/**
 * @file native/skia_backend_loader.c
 * @description Real C11 dynamic backend selector (LoadLibraryA/GetProcAddress
 * on Windows, dlopen/dlsym on POSIX) for io.github.awesome-os.cap-skia.
 *
 * Allows callers to swap between an upstream libskia.so / skia.dll and the
 * freestanding skia_abi_shard behind one sealed ABI. Never fakes upstream GPU
 * availability: reports isUpstreamGpu=true ONLY when a real upstream library
 * actually loads and exposes known upstream Skia indicator symbols.
 *
 * CLI flags:
 *   --lib <path>   Explicit shared library path to load (overrides env/defaults)
 *   --selftest     Run ABI self-test probes and emit structured JSON to stdout
 *
 * Environment:
 *   AWESOME_SKIA_LIB  Optional path to shared library when --lib is not passed
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#define AWESOME_SKIA_IMPORT __declspec(dllimport)
#define AWESOME_SKIA_PLATFORM "win32"
typedef HMODULE skia_lib_handle_t;
#else
#include <dlfcn.h>
#define AWESOME_SKIA_IMPORT
#define AWESOME_SKIA_PLATFORM "posix"
typedef void* skia_lib_handle_t;
#endif

AWESOME_SKIA_IMPORT uint32_t awesome_skia_abi_version(void);
AWESOME_SKIA_IMPORT uint32_t awesome_skia_surface_stride(uint32_t width, uint32_t bpp);
AWESOME_SKIA_IMPORT uint32_t awesome_skia_blend_rgba8(uint32_t dst, uint32_t src);

typedef uint32_t (*skia_abi_version_fn)(void);
typedef uint32_t (*skia_surface_stride_fn)(uint32_t width, uint32_t bpp);
typedef uint32_t (*skia_blend_rgba8_fn)(uint32_t dst, uint32_t src);

static skia_lib_handle_t skia_dl_open(const char* path) {
  if (path == NULL || path[0] == '\0') {
    return NULL;
  }
#if defined(_WIN32)
  return LoadLibraryA(path);
#else
  return dlopen(path, RTLD_LAZY | RTLD_LOCAL);
#endif
}

static void skia_dl_close(skia_lib_handle_t handle) {
  if (handle == NULL) {
    return;
  }
#if defined(_WIN32)
  (void)FreeLibrary(handle);
#else
  (void)dlclose(handle);
#endif
}

static int skia_dl_has_symbol(skia_lib_handle_t handle, const char* name) {
  if (handle == NULL || name == NULL) {
    return 0;
  }
#if defined(_WIN32)
  return GetProcAddress(handle, name) != NULL;
#else
  return dlsym(handle, name) != NULL;
#endif
}

static skia_abi_version_fn skia_dl_sym_version(skia_lib_handle_t handle, const char* name) {
  skia_abi_version_fn fn = NULL;
  if (handle == NULL || name == NULL) {
    return NULL;
  }
#if defined(_WIN32)
  FARPROC sym = GetProcAddress(handle, name);
  if (sym != NULL) {
    memcpy(&fn, &sym, sizeof(fn));
  }
#else
  void* sym = dlsym(handle, name);
  if (sym != NULL) {
    memcpy(&fn, &sym, sizeof(fn));
  }
#endif
  return fn;
}

static skia_surface_stride_fn skia_dl_sym_stride(skia_lib_handle_t handle, const char* name) {
  skia_surface_stride_fn fn = NULL;
  if (handle == NULL || name == NULL) {
    return NULL;
  }
#if defined(_WIN32)
  FARPROC sym = GetProcAddress(handle, name);
  if (sym != NULL) {
    memcpy(&fn, &sym, sizeof(fn));
  }
#else
  void* sym = dlsym(handle, name);
  if (sym != NULL) {
    memcpy(&fn, &sym, sizeof(fn));
  }
#endif
  return fn;
}

static skia_blend_rgba8_fn skia_dl_sym_blend(skia_lib_handle_t handle, const char* name) {
  skia_blend_rgba8_fn fn = NULL;
  if (handle == NULL || name == NULL) {
    return NULL;
  }
#if defined(_WIN32)
  FARPROC sym = GetProcAddress(handle, name);
  if (sym != NULL) {
    memcpy(&fn, &sym, sizeof(fn));
  }
#else
  void* sym = dlsym(handle, name);
  if (sym != NULL) {
    memcpy(&fn, &sym, sizeof(fn));
  }
#endif
  return fn;
}

static void json_print_string(const char* s) {
  putchar('"');
  if (s != NULL) {
    for (const unsigned char* p = (const unsigned char*)s; *p != '\0'; ++p) {
      switch (*p) {
        case '"':
          fputs("\\\"", stdout);
          break;
        case '\\':
          fputs("\\\\", stdout);
          break;
        case '\b':
          fputs("\\b", stdout);
          break;
        case '\f':
          fputs("\\f", stdout);
          break;
        case '\n':
          fputs("\\n", stdout);
          break;
        case '\r':
          fputs("\\r", stdout);
          break;
        case '\t':
          fputs("\\t", stdout);
          break;
        default:
          if (*p < 0x20u) {
            printf("\\u%04x", (unsigned int)*p);
          } else {
            putchar((int)*p);
          }
          break;
      }
    }
  }
  putchar('"');
}

/* Real upstream Skia C and Itanium C++ ABI indicator symbols. */
static const char* const kUpstreamIndicators[] = {
  "sk_surface_new_raster",
  "sk_surface_make_image_snapshot",
  "sk_canvas_save",
  "sk_paint_new",
  "gr_context_make_vulkan",
  "gr_direct_context_make_vulkan",
  "_ZN8SkCanvas4saveEv",
  "_ZN8SkCanvas9drawColorEj",
  "_ZN7SkPaintC1Ev",
  "_ZN9SkSurfaces6RasterERK11SkImageInfo",
};

static const size_t kUpstreamIndicatorCount =
    sizeof(kUpstreamIndicators) / sizeof(kUpstreamIndicators[0]);

static const char* const kDefaultCandidates[] = {
#if defined(_WIN32)
  "skia.dll",
  "libskia.so",
#else
  "libskia.so",
  "skia.dll",
#endif
};

static const size_t kDefaultCandidateCount =
    sizeof(kDefaultCandidates) / sizeof(kDefaultCandidates[0]);

static int run_probe(const char* explicit_lib, const char* search_source, int selftest) {
  skia_lib_handle_t handle = NULL;
  const char* loaded_path = NULL;

  if (explicit_lib != NULL && explicit_lib[0] != '\0') {
    handle = skia_dl_open(explicit_lib);
    if (handle != NULL) {
      loaded_path = explicit_lib;
    }
  } else {
    for (size_t i = 0u; i < kDefaultCandidateCount; ++i) {
      skia_lib_handle_t h = skia_dl_open(kDefaultCandidates[i]);
      if (h != NULL) {
        handle = h;
        loaded_path = kDefaultCandidates[i];
        break;
      }
    }
  }

  size_t upstream_matched = 0u;
  size_t matched_indices[16];
  size_t abi_matched = 0u;

  skia_abi_version_fn dyn_version = NULL;
  skia_surface_stride_fn dyn_stride = NULL;
  skia_blend_rgba8_fn dyn_blend = NULL;

  if (handle != NULL) {
    for (size_t i = 0u; i < kUpstreamIndicatorCount; ++i) {
      if (skia_dl_has_symbol(handle, kUpstreamIndicators[i])) {
        if (upstream_matched < sizeof(matched_indices) / sizeof(matched_indices[0])) {
          matched_indices[upstream_matched] = i;
        }
        upstream_matched++;
      }
    }

    dyn_version = skia_dl_sym_version(handle, "awesome_skia_abi_version");
    dyn_stride = skia_dl_sym_stride(handle, "awesome_skia_surface_stride");
    dyn_blend = skia_dl_sym_blend(handle, "awesome_skia_blend_rgba8");
    if (dyn_version != NULL) abi_matched++;
    if (dyn_stride != NULL) abi_matched++;
    if (dyn_blend != NULL) abi_matched++;
  }

  int is_upstream_gpu = (handle != NULL && upstream_matched > 0u) ? 1 : 0;
  const char* backend = is_upstream_gpu ? "upstream-skia" : "abi-shard";

  int used_dynamic_abi = (dyn_version != NULL && dyn_stride != NULL && dyn_blend != NULL) ? 1 : 0;
  const char* abi_source = used_dynamic_abi ? "dynamic" : "linked";

  uint32_t abi_ver = 0u;
  uint32_t stride_1920 = 0u;
  uint32_t blend_dst = 0xFF0000FFu;
  uint32_t blend_src = 0x8000FF00u;
  uint32_t blend_out = 0u;

  if (selftest || !is_upstream_gpu) {
    if (used_dynamic_abi) {
      abi_ver = dyn_version();
      stride_1920 = dyn_stride(1920u, 4u);
      blend_out = dyn_blend(blend_dst, blend_src);
    } else {
      abi_ver = awesome_skia_abi_version();
      stride_1920 = awesome_skia_surface_stride(1920u, 4u);
      blend_out = awesome_skia_blend_rgba8(blend_dst, blend_src);
    }
  }

  int ok = 1;
  if (selftest && !is_upstream_gpu) {
    if (abi_ver == 0u || stride_1920 != 7680u) {
      ok = 0;
    }
  }

  fputs("{\n", stdout);
  printf("  \"ok\": %s,\n", ok ? "true" : "false");
  fputs("  \"backend\": ", stdout);
  json_print_string(backend);
  fputs(",\n", stdout);
  printf("  \"isUpstreamGpu\": %s,\n", is_upstream_gpu ? "true" : "false");
  printf("  \"loadedLibrary\": %s,\n", handle != NULL ? "true" : "false");
  fputs("  \"libraryPath\": ", stdout);
  if (loaded_path != NULL) {
    json_print_string(loaded_path);
  } else {
    fputs("null", stdout);
  }
  fputs(",\n", stdout);
  fputs("  \"requestedLib\": ", stdout);
  if (explicit_lib != NULL && explicit_lib[0] != '\0') {
    json_print_string(explicit_lib);
  } else {
    fputs("null", stdout);
  }
  fputs(",\n", stdout);
  fputs("  \"searchSource\": ", stdout);
  json_print_string(search_source);
  fputs(",\n", stdout);
  fputs("  \"platform\": ", stdout);
  json_print_string(AWESOME_SKIA_PLATFORM);
  fputs(",\n", stdout);
  printf("  \"upstreamSymbolsMatched\": %zu,\n", upstream_matched);
  printf("  \"abiSymbolsMatched\": %zu,\n", abi_matched);
  fputs("  \"abiSymbolSource\": ", stdout);
  json_print_string(abi_source);
  fputs(",\n", stdout);
  fputs("  \"matchedSymbols\": [", stdout);
  size_t print_count = upstream_matched < (sizeof(matched_indices) / sizeof(matched_indices[0]))
                           ? upstream_matched
                           : (sizeof(matched_indices) / sizeof(matched_indices[0]));
  for (size_t i = 0u; i < print_count; ++i) {
    if (i > 0u) {
      fputs(", ", stdout);
    }
    json_print_string(kUpstreamIndicators[matched_indices[i]]);
  }
  fputs("],\n", stdout);
  fputs("  \"selftest\": {\n", stdout);
  printf("    \"abiVersion\": %u,\n", (unsigned int)abi_ver);
  printf("    \"stride1920x4\": %u,\n", (unsigned int)stride_1920);
  printf("    \"blendDst\": \"0x%08x\",\n", (unsigned int)blend_dst);
  printf("    \"blendSrc\": \"0x%08x\",\n", (unsigned int)blend_src);
  printf("    \"blendOut\": \"0x%08x\"\n", (unsigned int)blend_out);
  fputs("  }\n", stdout);
  fputs("}\n", stdout);

  if (handle != NULL) {
    skia_dl_close(handle);
  }

  return ok ? 0 : 1;
}

int main(int argc, char** argv) {
  const char* cli_lib = NULL;
  int selftest = 0;

  for (int i = 1; i < argc; ++i) {
    if (strcmp(argv[i], "--selftest") == 0) {
      selftest = 1;
    } else if (strcmp(argv[i], "--lib") == 0) {
      if (i + 1 >= argc) {
        fprintf(stderr, "error: --lib requires a path argument\n");
        return 2;
      }
      cli_lib = argv[++i];
    } else if (strncmp(argv[i], "--lib=", 6) == 0) {
      cli_lib = argv[i] + 6;
    } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
      fputs("usage: skia_backend_loader [--lib <path>] [--selftest]\n", stdout);
      return 0;
    } else {
      fprintf(stderr, "error: unknown argument '%s'\n", argv[i]);
      return 2;
    }
  }

  const char* selected_lib = NULL;
  char* env_buf = NULL;
  const char* search_source = "default";

  if (cli_lib != NULL && cli_lib[0] != '\0') {
    selected_lib = cli_lib;
    search_source = "cli";
  } else {
#if defined(_WIN32)
    size_t env_len = 0u;
    if (_dupenv_s(&env_buf, &env_len, "AWESOME_SKIA_LIB") == 0 &&
        env_buf != NULL && env_buf[0] != '\0') {
      selected_lib = env_buf;
      search_source = "env";
    }
#else
    const char* env_lib = getenv("AWESOME_SKIA_LIB");
    if (env_lib != NULL && env_lib[0] != '\0') {
      selected_lib = env_lib;
      search_source = "env";
    }
#endif
  }

  int rc = run_probe(selected_lib, search_source, selftest);
  free(env_buf);
  return rc;
}
