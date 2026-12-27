// This runner is only for the experimental FTLC reactor. The production
// loader rejects host imports, and the player never supplies WASI.
import {WASI} from 'node:wasi';
import {readFileSync} from 'node:fs';

export function openFtlc(path, size) {
  const file = readFileSync(path);
  const module = new WebAssembly.Module(file);
  const wasi = new WASI({version: 'preview1', args: [], env: {}, preopens: {}});
  const instance = new WebAssembly.Instance(module, wasi.getImportObject());
  wasi.initialize(instance);
  const api = instance.exports;
  // Melodica uses caller-owned memory and does not allocate while parsing.
  const base = api.memory.grow(Math.ceil(size / 65536)) * 65536;
  return {api, base, pointer: BigInt, bytes: Buffer.from(api.memory.buffer, base, size),
          fileSize: file.length, close() {}};
}
