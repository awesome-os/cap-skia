/**
 * @file src/capability.mts
 * @description Awesome-OS Capability entrypoint (`io.github.awesome-os.cap-skia`).
 */
import { readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import {
  checkSkiaRebuildNeeded,
  computeSkiaShardPlan,
  formatSkiaGnArgs,
  loadSkiaConfig,
  type SkiaCachedTriplet,
  type SkiaGnArgValue,
  type SkiaShardPlanOptions,
} from './index.mts';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');

export const capabilityManifest = JSON.parse(
  readFileSync(join(root, 'manifest.json'), 'utf8'),
) as Record<string, unknown>;

export {
  checkSkiaRebuildNeeded,
  computeSkiaShardPlan,
  formatSkiaGnArgs,
  loadSkiaConfig,
};

export function createSkiaCapability() {
  const config = loadSkiaConfig();

  return {
    'skia.shared': () => ({
      buildMode: config.buildMode,
      isComponentBuild: Boolean(config.gnArgs.is_component_build),
      sharedLibraries: [...config.sharedLibraries],
      abiExports: [...config.abiExports],
      channel: config.channel,
      upstreamRepo: config.upstreamRepo,
    }),
    'skia.surface': (options?: SkiaShardPlanOptions) => ({
      exports: config.abiExports,
      shardPlan: computeSkiaShardPlan(config, options),
    }),
    'skia.graphite': () => ({
      enabled: Boolean(config.gnArgs.skia_enable_graphite),
      vulkan: Boolean(config.gnArgs.skia_use_vulkan),
      gpu: Boolean(config.gnArgs.skia_enable_gpu),
    }),
    'skia.gnArgs': (overrides?: Record<string, SkiaGnArgValue>) =>
      formatSkiaGnArgs(config.gnArgs, overrides),
    'skia.checkRebuild': (
      cached?: SkiaCachedTriplet | string | null,
      options?: SkiaShardPlanOptions,
    ) => checkSkiaRebuildNeeded(computeSkiaShardPlan(config, options), cached),
  };
}
