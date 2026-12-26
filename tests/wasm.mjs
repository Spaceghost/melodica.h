import {check} from './wasm-abi.mjs';
check('melodica', process.argv[2] || new URL('../build/wasm/melodica-core.wasm', import.meta.url));
console.log('ok: C99 wasm32 protocol');
