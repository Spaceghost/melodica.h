import {readFileSync} from 'node:fs';

// Reserve one aligned block for a C99 reactor or a standalone Blood module.
// Neither module needs host imports. Only the Blood module owns an allocator.
export function openWasm(path, size) {
  const bytes = readFileSync(path);
  const module = new WebAssembly.Module(bytes);
  if (WebAssembly.Module.imports(module).length) throw new Error('Unexpected host imports');
  const api = new WebAssembly.Instance(module).exports;
  let base;
  if (api.__heap_base) {
    api._initialize();
    base = api.__heap_base.value >>> 0;
    const extra = base + size - api.memory.buffer.byteLength;
    if (extra > 0) api.memory.grow(Math.ceil(extra / 65536));
  } else {
    api.__wasm_call_ctors();
    base = api.blood_alloc(size, 16) >>> 0;
  }
  if (!base || base % 16) throw new Error('Failed to reserve aligned memory');
  return {
    api, base, fileSize: bytes.length,
    bytes: Buffer.from(api.memory.buffer, base, size),
    close() { api.blood_free?.(base, size); },
  };
}
