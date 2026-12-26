// Measure the two shipping modules, including the JS -> Wasm call. Initialize
// and copy the same fixture once outside the timed loop, as in the C harness.
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {openWasm} from '../tools/wasm.mjs';

const read = path => readFileSync(new URL(path, import.meta.url), 'utf8').trim();
const payload = read('./payload.inc').split('\n').map(line => JSON.parse(line)).join('');
const winner = read('../dist/WINNER');
const jobs = {lookup: 20000, track: 60000, login: 120000, escape: 75000};

function candidate(name, path) {
  const {api, base, bytes, fileSize, close} = openWasm(new URL(path, import.meta.url), 4096);
  let next = 512;
  function put(text) {
    const ptr = base + next;
    next += bytes.write(text, next);
    return ptr;
  }
  const json = put(payload);
  const n = Buffer.byteLength(payload);
  const audio = put('audioURL'), token = put('trackToken'), artist = put('artistName');
  const length = put('trackLength'), allow = put('allowSkip');
  const account = '{"authToken":"abcdefghij","username":"a_b_c","webName":"hello","userId":"1234"}';
  const login = put(account);
  const text = 'abcZ#\\'.repeat(32);
  const raw = put(text);
  assert.ok(next < bytes.length);

  let status = 0;
  const run = {
    lookup() {
      status |= api.melodica_find_string(json, n, audio, 8, base, base + 4);
      status |= api.melodica_find_string(json, n, token, 10, base, base + 4);
      status |= api.melodica_find_string(json, n, artist, 10, base, base + 4);
      status |= api.melodica_find_u64(json, n, length, 11, base);
      status |= api.melodica_find_bool(json, n, allow, 9, base);
    },
    track() { status |= api.melodica_parse_track(json, n, base); },
    login() { status |= api.melodica_parse_login(login, account.length, base); },
    escape() { status |= api.melodica_json_escape(raw, text.length, base + 16, 496, base); },
  };
  const samples = {};
  function trial(key, warmup) {
    const fn = run[key], loops = jobs[key];
    const start = performance.now();
    for (let i = 0; i < loops; ++i) fn();
    const ns = (performance.now() - start) * 1e6 / loops / (key === 'lookup' ? 5 : 1);
    assert.equal(status, 0, name + ' / ' + key);
    if (!warmup) (samples[key] ??= []).push(ns);
  }
  function report() {
    const median = key => Math.round(samples[key].sort((a, b) => a - b)[3]);
    console.log([name, fileSize, ...Object.keys(jobs).map(median)].join('\t'));
    close();
  }
  return {trial, report};
}

const a = candidate(winner, '../build/wasm/melodica-core.wasm');
const b = candidate('blood', '../build/blood/melodica.wasm');
for (let i = 0; i <= 7; ++i) {
  const keys = Object.keys(jobs);
  if (i % 2) keys.reverse();
  for (const key of keys) {
    for (const c of i % 2 ? [b, a] : [a, b]) c.trial(key, i === 0);
  }
}
console.log(['name', 'wasm_bytes', ...Object.keys(jobs).map(k => k + '_ns')].join('\t'));
a.report();
b.report();
