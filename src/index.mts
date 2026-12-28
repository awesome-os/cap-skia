/**
 * @file src/index.mts
 * @description Shared-component Skia capability utilities (`io.github.awesome-os.cap-skia`).
 * Loads `skia.config.json`, formats deterministic GN build arguments, computes
 * shard content hashes, and decides whether a native rebuild is needed vs.
 * reusing a cached SemVer-Triplet OCI shard.
 */
import { createHash } from 'node:crypto';
import { readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { SkiaValidationError } from './errors.mts';
export * from './errors.mts';

export type SkiaGnArgValue = boolean | number | string;

export interface SkiaGnArgs {
  is_component_build: boolean;
  is_official_build: boolean;
  skia_use_vulkan: boolean;
  skia_enable_gpu: boolean;
  skia_enable_graphite: boolean;
  skia_use_system_expat: boolean;
  skia_use_system_zlib: boolean;
  skia_use_system_libpng: boolean;
  skia_use_system_libwebp: boolean;
  [key: string]: SkiaGnArgValue;
}

export interface SkiaConfig {
  upstreamRepo: string;
  channel: string;
  upstreamRef?: string;
  buildMode: 'shared-component' | string;
  gnArgs: SkiaGnArgs;
  sharedLibraries: string[];
  abiExports: string[];
}

export interface SkiaShardPlanOptions {
  targetArch?: string;
  optFlags?: string;
  gnOverrides?: Record<string, SkiaGnArgValue>;
}

export interface SkiaShardPlan {
  repo: string;
  channel: string;
  upstreamRef: string;
  buildMode: string;
  targetArch: string;
  optFlags: string;
  gnArgsString: string;
  sharedLibraries: string[];
  abiExports: string[];
  gnArgsHash: string;
  abiHash: string;
  shardHash: string;
}

export interface SkiaCachedTriplet {
  shardHash?: string;
  abiHash?: string;
  version?: string;
}

export interface SkiaRebuildDecision {
  rebuildNeeded: boolean;
  cacheHit: boolean;
  reason: string;
  currentShardHash: string;
  cachedShardHash: string | null;
}

const root = join(dirname(fileURLToPath(import.meta.url)), '..');

function sha256Hex(payload: string): string {
  return createHash('sha256').update(payload, 'utf8').digest('hex');
}

/**
 * Loads and validates `skia.config.json` from the repository root (or an
 * explicit override path).
 */
export function loadSkiaConfig(configPath = join(root, 'skia.config.json')): SkiaConfig {
  const raw = readFileSync(configPath, 'utf8');
  const parsed = JSON.parse(raw) as SkiaConfig;
  if (!parsed || typeof parsed !== 'object') {
    throw new SkiaValidationError(`Invalid skia.config.json at ${configPath}`);
  }
  if (!parsed.gnArgs || typeof parsed.gnArgs !== 'object') {
    throw new SkiaValidationError(`Missing gnArgs in ${configPath}`);
  }
  return parsed;
}

export const SKIA_CONFIG: SkiaConfig = loadSkiaConfig();

function formatGnValue(value: SkiaGnArgValue): string {
  if (typeof value === 'boolean') return value ? 'true' : 'false';
  if (typeof value === 'number') return String(value);
  return JSON.stringify(value);
}

/**
 * Deterministically formats a GN arguments object into a single GN `--args`
 * string (`key=value ...`, sorted by key).
 */
export function formatSkiaGnArgs(
  gnArgs: Record<string, SkiaGnArgValue> = SKIA_CONFIG.gnArgs,
  overrides: Record<string, SkiaGnArgValue> = {},
): string {
  const merged: Record<string, SkiaGnArgValue> = { ...gnArgs, ...overrides };
  return Object.keys(merged)
    .sort()
    .map((key) => `${key}=${formatGnValue(merged[key])}`)
    .join(' ');
}

/**
 * Computes a deterministic content-addressed shard plan for building or
 * verifying the shared-component `libskia` capability.
 */
export function computeSkiaShardPlan(
  config: SkiaConfig = SKIA_CONFIG,
  options: SkiaShardPlanOptions = {},
): SkiaShardPlan {
  const targetArch = options.targetArch ?? process.env.AWESOME_TARGET_ARCH ?? 'x86_64';
  const optFlags = options.optFlags ?? process.env.AWESOME_OPT_FLAGS ?? '-O2 -march=x86-64';
  const gnArgsString = formatSkiaGnArgs(config.gnArgs, options.gnOverrides);
  const sharedLibraries = [...config.sharedLibraries].sort();
  const abiExports = [...config.abiExports].sort();
  const upstreamRef = config.upstreamRef ?? config.channel;

  const gnArgsHash = sha256Hex(gnArgsString).slice(0, 16);
  const abiHash = sha256Hex(
    JSON.stringify({
      buildMode: config.buildMode,
      sharedLibraries,
      abiExports,
      is_component_build: Boolean(
        options.gnOverrides?.is_component_build ?? config.gnArgs.is_component_build,
      ),
    }),
  ).slice(0, 16);

  const shardHash = sha256Hex(
    JSON.stringify({
      upstreamRepo: config.upstreamRepo,
      channel: config.channel,
      upstreamRef,
      buildMode: config.buildMode,
      targetArch,
      optFlags,
      gnArgsHash,
      abiHash,
    }),
  );

  return {
    repo: config.upstreamRepo,
    channel: config.channel,
    upstreamRef,
    buildMode: config.buildMode,
    targetArch,
    optFlags,
    gnArgsString,
    sharedLibraries,
    abiExports,
    gnArgsHash,
    abiHash,
    shardHash,
  };
}

/**
 * Determines whether a Skia shard rebuild is required or whether a cached
 * SemVer-Triplet shard can be reused without recompiling.
 */
export function checkSkiaRebuildNeeded(
  plan: SkiaShardPlan,
  cached?: SkiaCachedTriplet | string | null,
): SkiaRebuildDecision {
  const cachedHash =
    typeof cached === 'string' ? cached : (cached?.shardHash ?? null);

  if (!cachedHash) {
    return {
      rebuildNeeded: true,
      cacheHit: false,
      reason: 'No cached Skia triplet shard hash present; full shared-component build required.',
      currentShardHash: plan.shardHash,
      cachedShardHash: null,
    };
  }

  if (cachedHash === plan.shardHash) {
    return {
      rebuildNeeded: false,
      cacheHit: true,
      reason: 'Cached Skia triplet shard hash matches current plan; skipping rebuild.',
      currentShardHash: plan.shardHash,
      cachedShardHash: cachedHash,
    };
  }

  return {
    rebuildNeeded: true,
    cacheHit: false,
    reason: `Skia shard hash mismatch (cached=${cachedHash.slice(0, 12)}, current=${plan.shardHash.slice(0, 12)}); incremental rebuild required.`,
    currentShardHash: plan.shardHash,
    cachedShardHash: cachedHash,
  };
}
