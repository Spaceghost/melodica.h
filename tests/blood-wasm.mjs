import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';

// Exercise the public wasm32 C layout, including bytes just past each output.
// Use one allocation so memory.grow cannot invalidate the caller's Buffer.
function check(name) {
  const path = new URL('../build/blood/' + name + '.wasm', import.meta.url);
  const mod = new WebAssembly.Module(readFileSync(path));
  assert.deepEqual(WebAssembly.Module.imports(mod), []);
  const api = new WebAssembly.Instance(mod).exports;
  api.__wasm_call_ctors();
  const size = 4096;
  const base = api.blood_alloc(size, 16) >>> 0;
  assert.ok(base && base % 16 === 0);
  const bytes = Buffer.from(api.memory.buffer, base, size);
  const input = (s, at = 512) => [base + at, bytes.write(s, at)];
  const key = s => input(s, 256);
  const word = at => bytes.readUInt32LE(at);
  const slice = at => bytes.toString('utf8', 512 + word(at), 512 + word(at) + word(at + 4));
  const reset = () => bytes.fill(0xee, 0, 256);
  const guard = end => assert.equal(bytes.readUInt32LE(end), 0xeeeeeeee);

  const find = api[name + '_find_string'];
  reset();
  const json = input('{"note":"☀","songTitle":"Café\\n雪"}');
  assert.equal(find(...json, ...key('songTitle'), base, base + 4), 0);
  assert.equal(slice(0), 'Café\\n雪');
  guard(8);
  assert.equal(find(...json, ...key('missing'), base, base + 4), 1);
  assert.equal(find(...json, 0, 0, base, base + 4), 4);
  assert.equal(find(...input('{"x":"bad\\q"}'), ...key('x'), base, base + 4), 2);
  if (name === 'lab') return api.blood_free(base, size);

  assert.equal(api.melodica_version(), 0x0400);
  reset();
  assert.equal(api.melodica_find_bool(...input('{"ok":true}'), ...key('ok'), base), 0);
  assert.equal(word(0), 1);
  guard(4);
  const max = 2n ** 64n - 1n;
  assert.equal(api.melodica_find_u64(...input('{"n":' + max + '}'), ...key('n'), base), 0);
  assert.equal(bytes.readBigUInt64LE(), max);
  guard(8);
  assert.equal(api.melodica_find_u64(...input('{"n":' + (max + 1n) + '}'), ...key('n'), base), 5);

  for (const [kind, width, fields] of [
    ['track', 80, {songTitle:'雪', artistName:'artist', albumTitle:'album', trackToken:'token',
                   stationId:'station', audioURL:'url', audioEncoding:'aac'}],
    ['station', 44, {stationId:'s', pandoraId:'p', artId:'a', name:'name', creatorWebname:'user'}],
    ['login', 36, {authToken:'token', username:'user', webName:'name', userId:'id'}],
  ]) {
    reset();
    const values = Object.values(fields);
    if (kind === 'track') Object.assign(fields, {trackLength: 4294967300, allowSkip: true});
    assert.equal(api['melodica_parse_' + kind](...input(JSON.stringify(fields)), base), 0);
    assert.equal(word(0), (1 << Object.keys(fields).length) - 1);
    values.forEach((v, i) => assert.equal(slice(4 + i * 8), v));
    if (kind === 'track') {
      assert.equal(bytes.readBigUInt64LE(64), 4294967300n);
      assert.equal(word(72), 1);
    }
    guard(width);
    if (kind === 'login') continue;

    reset();
    const first = Object.keys(fields)[0];
    const list = input(JSON.stringify({[kind + 's']: [{[first]:'one'}, {[first]:'two'}]}));
    bytes.writeUInt32LE(0, 96);
    const next = () => api['melodica_' + kind + '_next'](...list, base + 96, base);
    for (const expected of ['one', 'two']) {
      assert.equal(next(), 0);
      assert.equal(slice(4), expected);
      guard(width);
      guard(100);
    }
    assert.equal(next(), 1);
  }

  for (const [fn, args, result] of [
    ['json_escape', ['\0\n"\\'], '\\u0000\\n\\"\\\\'],
    ['login_body', ['u"ser', 'p\\ass'], {username:'u"ser', password:'p\\ass'}],
    ['stations_body', [4294967295, 10], {pageSize:4294967295, startIndex:10}],
    ['playlist_body', ['s', 1, 'aac'], {stationId:'s', isStationStart:true, fragmentRequestReason:'Normal', audioFormat:'aac'}],
    ['feedback_body', ['t', 0], {trackToken:'t', isPositive:false}],
    ['tired_body', ['t'], {trackToken:'t'}],
    ['narrative_body', ['s', 'm'], {musicId:'m', stationId:'s'}],
    ['track_started_body', ['t'], {trackToken:'t'}],
    ['playback_paused_body', [1], {sync:true}],
    ['station_details_body', ['s', 1], {stationId:'s', isCurrentStation:true}],
    ['station_feedback_body', ['s', 100, 25, 0], {pageSize:100, startIndex:25, stationId:'s', positive:false}],
  ]) {
    const params = args.flatMap((x, i) => typeof x === 'string' ? input(x, 512 + i * 128) : x);
    const expected = typeof result === 'string' ? result : JSON.stringify(result);
    const n = Buffer.byteLength(expected);
    for (const cap of [n - 1, n]) {
      reset();
      assert.equal(api['melodica_' + fn](...params, base + 16, cap, base), cap < n ? 3 : 0, fn);
      assert.ok(word(0) <= cap);
      if (cap === n) assert.equal(word(0), n);
      assert.equal(bytes.toString('utf8', 16, 16 + word(0)), expected.slice(0, word(0)));
      guard(4);
      guard(16 + cap);
    }
  }
  api.blood_free(base, size);
}

check('melodica');
check('lab');
console.log('ok: Blood wasm32 protocol and lookup lab');
