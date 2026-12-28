/**
 * @file src/errors.mts
 * @description Canonical named error classes aligned with `react-native-skia` v3
 * (Graphite + Dawn) error semantics: factories throw named errors instead of
 * returning `null`; promises reject with named errors instead of resolving `null`.
 * Zero dependencies, zero `node:*`, `erasableSyntaxOnly: true`.
 */
export type SkiaErrorName =
  | 'SkiaValidationError'
  | 'SkiaDecodeError'
  | 'SkiaGPUUnavailableError'
  | 'SkiaOutOfMemoryError'
  | 'SkiaInternalError'
  | 'SkSLCompilationError';

export class SkiaError extends Error {
  override readonly name: SkiaErrorName;

  constructor(name: SkiaErrorName, message: string, options?: ErrorOptions) {
    super(message, options);
    this.name = name;
  }
}

export class SkiaValidationError extends SkiaError {
  constructor(message: string, options?: ErrorOptions) {
    super('SkiaValidationError', message, options);
  }
}

export class SkiaDecodeError extends SkiaError {
  constructor(message: string, options?: ErrorOptions) {
    super('SkiaDecodeError', message, options);
  }
}

export class SkiaGPUUnavailableError extends SkiaError {
  constructor(message: string, options?: ErrorOptions) {
    super('SkiaGPUUnavailableError', message, options);
  }
}

export class SkiaOutOfMemoryError extends SkiaError {
  constructor(message: string, options?: ErrorOptions) {
    super('SkiaOutOfMemoryError', message, options);
  }
}

export class SkiaInternalError extends SkiaError {
  constructor(message: string, options?: ErrorOptions) {
    super('SkiaInternalError', message, options);
  }
}

export interface SkSLDiagnostic {
  readonly line: number;
  readonly message: string;
}

export class SkSLCompilationError extends SkiaError {
  readonly messages: readonly SkSLDiagnostic[];

  constructor(message: string, messages: readonly SkSLDiagnostic[] = [], options?: ErrorOptions) {
    super('SkSLCompilationError', message, options);
    this.messages = messages;
  }
}
