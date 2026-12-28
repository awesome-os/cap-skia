# awesome-os/cap-skia

Shared-component Skia 2D/GPU graphics capability (`io.github.awesome-os.cap-skia`) for Awesome-OS / Osmium.

> **Positioning:** `react-native-skia` is the developer-facing widget & drawing API (hooks, animations, Expo, community). **`cap-skia` + `cap-dawn` are the OS-level sealed binary layer underneath it** — providing one verified `libskia.so` + one shared `libwebgpu_dawn.so` (plus freestanding `abi-shard` for UEFI GOP / WASM32 / recovery) with zero duplicate copies.

One sealed C ABI, **three interchangeable backends** (zero app code changes, verified via `schemaVersion: 3` `.oci.json` + SHA-256):

| Backend | Build / Artifact | Role |
| :--- | :--- | :--- |
| **`graphite`** *(default)* | `libskia.so`, `libskparagraph.so`, `libskshaper.so` (`skia_enable_graphite=true`, `skia_use_vulkan=true`) | Modern GPU renderer (Vulkan / WebGPU interop, lockstep `dawnRef` pinned to `cap-dawn`) |
| **`ganesh`** | `libskia.so`, `libskparagraph.so`, `libskshaper.so` (`skia_enable_graphite=false`, `skia_use_gl=true`) | OpenGL GPU backend for non-Vulkan hardware, VMs, and embedded displays |
| **`abi-shard`** | `skia_abi_shard.{dll,so,dylib,wasm}` (`native/skia_abi_shard.c`, zero libc / zero `<math.h>`) | Freestanding C11 RGBA8 software rasterizer (CLI/PNG, WASM32, UEFI GOP `boot_scene.h`) |

## Targets & Prebuilt Releases

- **Verified green:** Linux x86_64 (`libskia.so` live `dlopen` `isUpstreamGpu: true` + `skia_abi_shard.so`), Windows x86_64 (`skia_abi_shard.dll`), Android arm64 (API 26+), WASM32 freestanding, Web (Canvas2D + dual-pass WebGPU), UEFI GOP (`bgra8`/`rgba8`).
- **Ready opt-in (`prebuild-extra-targets.yml`):** macOS arm64, iOS arm64 (15.1+), tvOS arm64 (15.1+), Mac Catalyst arm64 (15.1+).
- **Permanent release:** [`v0.1.0`](https://github.com/awesome-os/cap-skia/releases/tag/v0.1.0) (**11 assets** incl. upstream `libskia.so`, `libskparagraph.so`, `libskshaper.so`, `.oci.json`, `SHA256SUMS.txt`).

## Lockstep Dawn Alignment

`skia.config.json` pins `dawnRef` (`799aeec2346f2aa106bcca967efaab64d9bf4a6f`) and `dawnCapability` (`io.github.awesome-os.cap-dawn`) so `cap-skia` and `cap-dawn` roll together against one shared monolithic `libwebgpu_dawn.so` — zero duplicate Dawn copies, zero version mismatch.

## Runtime Error Semantics

`src/errors.mts` exports canonical named error classes (`SkiaValidationError`, `SkiaDecodeError`, `SkiaGPUUnavailableError`, `SkiaOutOfMemoryError`, `SkiaInternalError`, `SkSLCompilationError`) instead of returning silent `null`.

## Commands

```bash
node scripts/build-native.mts          # Compile skia_abi_shard + schemaVersion 3 .oci.json
node scripts/build-native.mts --check  # Verify exports & descriptor
npm test                               # Run unit tests
node --test tests/backend-loader.test.mts
npm run sync:upstream                  # Check upstream Skia ref
```

## Runtime Backend Selection (`skia_backend_loader`)

```bash
./dist/skia_backend_loader --selftest                               # abi-shard fallback (isUpstreamGpu: false)
AWESOME_SKIA_LIB=/path/to/libskia.so ./dist/skia_backend_loader --selftest  # graphite or ganesh (isUpstreamGpu: true)
```

## License

Apache-2.0 (2027 AwesomeOs contributors)
