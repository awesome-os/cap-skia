import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import test from 'node:test';
import { fileURLToPath } from 'node:url';
import {
  checkSkiaRebuildNeeded,
  computeSkiaShardPlan,
  formatSkiaGnArgs,
  loadSkiaConfig,
} from '../src/index.mts';
import {
  capabilityManifest,
  createSkiaCapability,
} from '../src/capability.mts';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');

test('skia.config.json defines shared-component libskia with Graphite & Vulkan enabled', () => {
  const cfg = loadSkiaConfig();
  assert.equal(cfg.upstreamRepo, 'https://skia.googlesource.com/skia');
  assert.equal(cfg.channel, 'chrome/m136');
  assert.equal(cfg.buildMode, 'shared-component');
  assert.equal(cfg.gnArgs.is_component_build, true);
  assert.equal(cfg.gnArgs.is_official_build, true);
  assert.equal(cfg.gnArgs.skia_use_vulkan, true);
  assert.equal(cfg.gnArgs.skia_enable_gpu, true);
  assert.equal(cfg.gnArgs.skia_enable_graphite, true);
  assert.equal(cfg.gnArgs.skia_use_system_expat, true);
  assert.equal(cfg.gnArgs.skia_use_system_zlib, true);
  assert.equal(cfg.gnArgs.skia_use_system_libpng, true);
  assert.equal(cfg.gnArgs.skia_use_system_libwebp, true);

  assert.deepEqual(cfg.sharedLibraries, [
    'libskia.so',
    'libskparagraph.so',
    'libskshaper.so',
  ]);
  assert.deepEqual(cfg.abiExports, [
    'skia.surface',
    'skia.canvas',
    'skia.graphite',
    'skia.shader',
  ]);
});

test('formatSkiaGnArgs produces deterministic sorted GN args string with override support', () => {
  const cfg = loadSkiaConfig();
  const formatted = formatSkiaGnArgs(cfg.gnArgs);
  assert.ok(formatted.includes('is_component_build=true'));
  assert.ok(formatted.includes('is_official_build=true'));
  assert.ok(formatted.includes('skia_enable_graphite=true'));
  assert.ok(formatted.includes('skia_use_vulkan=true'));

  // Verify deterministic alphabetical ordering
  const keys = formatted.split(' ').map((kv) => kv.split('=')[0]);
  assert.deepEqual(keys, [...keys].sort());

  // Verify overrides apply cleanly without mutating base config
  const overridden = formatSkiaGnArgs(cfg.gnArgs, {
    target_cpu: 'arm64',
    skia_enable_graphite: false,
  });
  assert.ok(overridden.includes('target_cpu="arm64"'));
  assert.ok(overridden.includes('skia_enable_graphite=false'));
  assert.equal(cfg.gnArgs.skia_enable_graphite, true);
});

test('computeSkiaShardPlan & checkSkiaRebuildNeeded skip rebuild when shard hashes match', () => {
  const cfg = loadSkiaConfig();
  const planA = computeSkiaShardPlan(cfg, {
    targetArch: 'x86_64_v3',
    optFlags: '-O3 -march=x86-64-v3',
  });
  const planB = computeSkiaShardPlan(cfg, {
    targetArch: 'x86_64_v3',
    optFlags: '-O3 -march=x86-64-v3',
  });

  assert.equal(planA.shardHash, planB.shardHash);
  assert.equal(planA.abiHash, planB.abiHash);
  assert.equal(planA.gnArgsHash, planB.gnArgsHash);
  assert.match(planA.shardHash, /^[a-f0-9]{64}$/);

  // Matching cached shard hash -> skip rebuild
  const hit = checkSkiaRebuildNeeded(planA, { shardHash: planB.shardHash });
  assert.equal(hit.rebuildNeeded, false);
  assert.equal(hit.cacheHit, true);

  // Missing cached shard hash -> rebuild required
  const cold = checkSkiaRebuildNeeded(planA, null);
  assert.equal(cold.rebuildNeeded, true);
  assert.equal(cold.cacheHit, false);

  // Modified GN args -> different shard hash -> rebuild required
  const planChanged = computeSkiaShardPlan(cfg, {
    targetArch: 'x86_64_v3',
    optFlags: '-O3 -march=x86-64-v3',
    gnOverrides: { skia_use_vulkan: false },
  });
  assert.notEqual(planChanged.shardHash, planA.shardHash);
  const miss = checkSkiaRebuildNeeded(planChanged, { shardHash: planA.shardHash });
  assert.equal(miss.rebuildNeeded, true);
  assert.equal(miss.cacheHit, false);
});

test('Capability manifest, runtime entrypoint, and prebuilt/manifest conform to SemVer-Triplet Algebra', () => {
  assert.equal(capabilityManifest.id, 'io.github.awesome-os.cap-skia');
  assert.equal(capabilityManifest.license, 'Apache-2.0');
  assert.equal(capabilityManifest.isolation, 'native-abi');
  assert.deepEqual(capabilityManifest.kinds, ['library', 'graphics']);
  assert.deepEqual(capabilityManifest.provides, [
    'skia.shared',
    'skia.surface',
    'skia.graphite',
    'skia.gnArgs',
  ]);
  assert.match(
    String(capabilityManifest.version),
    /^0\.0\.0-t[a-f0-9]{8}\.[a-f0-9]{8}\.[a-f0-9]{8}\.0$/,
  );

  const cap = createSkiaCapability();
  const shared = cap['skia.shared']();
  assert.equal(shared.buildMode, 'shared-component');
  assert.equal(shared.isComponentBuild, true);

  const graphite = cap['skia.graphite']();
  assert.equal(graphite.enabled, true);
  assert.equal(graphite.vulkan, true);

  const gnArgs = cap['skia.gnArgs']();
  assert.ok(gnArgs.includes('is_component_build=true'));

  const prebuiltText = readFileSync(join(root, 'prebuilt', 'manifest'), 'utf8');
  assert.match(prebuiltText, /^abi=[a-f0-9]{8}$/m);
  assert.match(prebuiltText, /^signature=[a-f0-9]{8}$/m);
  assert.match(prebuiltText, /^impl=[a-f0-9]{8}$/m);
});

test('sync-upstream.mts dry-run returns structured JSON without modifying config', () => {
  const out = execFileSync(process.execPath, [join(root, 'scripts', 'sync-upstream.mts')], {
    env: { ...process.env, AWESOME_SYNC_DRY_RUN: 'true' },
    encoding: 'utf8',
  });
  const parsed = JSON.parse(out.trim()) as {
    ok: boolean;
    changed: boolean;
    upstreamRef: string;
    rebuildNeeded: boolean;
  };
  assert.equal(parsed.ok, true);
  assert.equal(parsed.changed, false);
  assert.equal(parsed.rebuildNeeded, false);
  assert.ok(typeof parsed.upstreamRef === 'string' && parsed.upstreamRef.length > 0);
});

test('native/skia_abi_shard.c exports required freestanding C11 ABI entrypoints', () => {
  const cSource = readFileSync(join(root, 'native', 'skia_abi_shard.c'), 'utf8');
  assert.ok(cSource.includes('awesome_skia_abi_version'));
  assert.ok(cSource.includes('awesome_skia_surface_stride'));
  assert.ok(cSource.includes('awesome_skia_blend_rgba8'));
  const buildNative = readFileSync(join(root, 'scripts', 'build-native.mts'), 'utf8');
  assert.ok(buildNative.includes('libawesome_skia_abi.so'));
});
