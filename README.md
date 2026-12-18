# awesome-os/cap-skia

Shared-component Skia 2D/GPU graphics capability (`io.github.awesome-os.cap-skia`) for Awesome-OS / Osmium.

Builds `libskia.so`, `libskparagraph.so`, and `libskshaper.so` **once** with `is_component_build = true` (Graphite + Vulkan enabled, system `expat`/`zlib`/`libpng`/`libwebp`), so downstream native capabilities can link and reuse the exact same verified SemVer-Triplet OCI shard without recompiling Skia:

- **`cap-chromium-content`** — Chromium Blink/Content renderer sharing `libskia`
- **Osmium compositor** — Direct Skia Graphite/Vulkan surface & shader composition
- **ChromeOS / Ash extensions** — Future UI shell and Aura/Ash surface consumers

## Exports & ABI

- **Capability ID**: `io.github.awesome-os.cap-skia`
- **Isolation**: `native-abi`
- **Provides**: `skia.shared`, `skia.surface`, `skia.graphite`, `skia.gnArgs`
- **Shared Libraries**: `libskia.so`, `libskparagraph.so`, `libskshaper.so`
- **ABI Exports**: `skia.surface`, `skia.canvas`, `skia.graphite`, `skia.shader`

## Commands

```bash
npm run build:prebuilt
npm run sync:upstream
npm test
```

## License

Apache-2.0 (2027 AwesomeOs contributors)
