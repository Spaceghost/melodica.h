import {check} from './wasm-abi.mjs';

for (const name of ['melodica', 'lab']) {
  check(name, new URL('../build/blood/' + name + '.wasm', import.meta.url));
}
console.log('ok: Blood wasm32 protocol and lookup lab');
