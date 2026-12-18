#!/usr/bin/env node
/**
 * @file scripts/sync-upstream.mts
 * @description Checks the upstream Skia branch ref configured in `skia.config.json`
 * (gracefully handling offline and `AWESOME_SYNC_DRY_RUN=true` modes) and prints a
 * JSON summary `{ ok, changed, upstreamRef, rebuildNeeded }`.
 */
import { execFileSync } from 'node:child_process';
import { writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadSkiaConfig } from '../src/index.mts';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const configPath = join(root, 'skia.config.json');
const config = loadSkiaConfig(configPath);

const dryRun =
  process.env.AWESOME_SYNC_DRY_RUN === 'true' ||
  process.env.AWESOME_SYNC_DRY_RUN === '1' ||
  process.argv.includes('--dry-run');

const upstreamRepo = process.env.AWESOME_UPSTREAM_URL || config.upstreamRepo;
const channel = process.env.AWESOME_UPSTREAM_REF || config.channel;
const currentRef = config.upstreamRef || channel;

function resolveRemoteRef(repo: string, branch: string): string | null {
  try {
    const out = execFileSync(
      'git',
      ['ls-remote', repo, `refs/heads/${branch}`],
      {
        encoding: 'utf8',
        stdio: ['ignore', 'pipe', 'pipe'],
        timeout: 10000,
      },
    ).trim();
    if (!out) return null;
    const firstLine = out.split(/\r?\n/)[0] ?? '';
    const hash = firstLine.split(/\s+/)[0]?.trim();
    return hash && /^[a-f0-9]{40}$/i.test(hash) ? hash : null;
  } catch {
    return null;
  }
}

let upstreamRef = currentRef;
let changed = false;
let rebuildNeeded = false;

if (!dryRun) {
  const remoteHash = resolveRemoteRef(upstreamRepo, channel);
  if (remoteHash) {
    upstreamRef = remoteHash;
    if (config.upstreamRef !== remoteHash) {
      changed = true;
      rebuildNeeded = true;
      const updated = { ...config, upstreamRef: remoteHash };
      writeFileSync(configPath, `${JSON.stringify(updated, null, 2)}\n`, 'utf8');
    }
  }
}

console.log(
  JSON.stringify({
    ok: true,
    changed,
    upstreamRef,
    rebuildNeeded,
  }),
);
