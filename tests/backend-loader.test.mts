import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { existsSync } from 'node:fs';
import { dirname, join } from 'node:path';
import test from 'node:test';
import { fileURLToPath } from 'node:url';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const loaderBin = join(
  root,
  'dist',
  process.platform === 'win32' ? 'skia_backend_loader.exe' : 'skia_backend_loader',
);
const shardLib = join(
  root,
  'dist',
  process.platform === 'win32' ? 'skia_abi_shard.dll' : 'libawesome_skia_abi.so',
);

interface LoaderReport {
  ok: boolean;
  backend: string;
  isUpstreamGpu: boolean;
  loadedLibrary: boolean;
  libraryPath: string | null;
  requestedLib: string | null;
  searchSource: string;
  platform: string;
  upstreamSymbolsMatched: number;
  abiSymbolsMatched: number;
  abiSymbolSource: string;
  matchedSymbols: string[];
  selftest: {
    abiVersion: number;
    stride1920x4: number;
    blendDst: string;
    blendSrc: string;
    blendOut: string;
  };
}

test('skia_backend_loader --selftest reports abi-shard honestly when no upstream libskia exists', (t) => {
  if (!existsSync(loaderBin)) {
    t.skip(`compiled backend loader not present at ${loaderBin}`);
    return;
  }

  const out = execFileSync(loaderBin, ['--selftest'], {
    cwd: root,
    encoding: 'utf8',
    env: { ...process.env, AWESOME_SKIA_LIB: '' },
  });
  const report = JSON.parse(out) as LoaderReport;

  assert.equal(report.ok, true);
  assert.equal(report.backend, 'abi-shard');
  assert.equal(report.isUpstreamGpu, false);
  assert.equal(report.loadedLibrary, false);
  assert.equal(report.searchSource, 'default');
  assert.equal(report.upstreamSymbolsMatched, 0);
  assert.equal(report.abiSymbolSource, 'linked');
  assert.equal(report.selftest.abiVersion, 1);
  assert.equal(report.selftest.stride1920x4, 7680);
  assert.equal(report.selftest.blendOut, '0xff00807f');
});

test('skia_backend_loader --lib loads skia_abi_shard dynamically without claiming upstream GPU', (t) => {
  if (!existsSync(loaderBin) || !existsSync(shardLib)) {
    t.skip('compiled backend loader or skia_abi_shard library not present');
    return;
  }

  const out = execFileSync(loaderBin, ['--lib', shardLib, '--selftest'], {
    cwd: root,
    encoding: 'utf8',
  });
  const report = JSON.parse(out) as LoaderReport;

  assert.equal(report.ok, true);
  assert.equal(report.backend, 'abi-shard');
  assert.equal(report.isUpstreamGpu, false);
  assert.equal(report.loadedLibrary, true);
  assert.equal(report.searchSource, 'cli');
  assert.equal(report.upstreamSymbolsMatched, 0);
  assert.equal(report.abiSymbolsMatched, 3);
  assert.equal(report.abiSymbolSource, 'dynamic');
  assert.equal(report.selftest.abiVersion, 1);
  assert.equal(report.selftest.stride1920x4, 7680);
  assert.equal(report.selftest.blendOut, '0xff00807f');
});

test('skia_backend_loader respects AWESOME_SKIA_LIB env var', (t) => {
  if (!existsSync(loaderBin) || !existsSync(shardLib)) {
    t.skip('compiled backend loader or skia_abi_shard library not present');
    return;
  }

  const out = execFileSync(loaderBin, ['--selftest'], {
    cwd: root,
    encoding: 'utf8',
    env: { ...process.env, AWESOME_SKIA_LIB: shardLib },
  });
  const report = JSON.parse(out) as LoaderReport;

  assert.equal(report.ok, true);
  assert.equal(report.backend, 'abi-shard');
  assert.equal(report.isUpstreamGpu, false);
  assert.equal(report.loadedLibrary, true);
  assert.equal(report.searchSource, 'env');
  assert.equal(report.abiSymbolsMatched, 3);
  assert.equal(report.abiSymbolSource, 'dynamic');
});
