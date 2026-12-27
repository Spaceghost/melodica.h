import assert from 'node:assert/strict';
import {openWasm} from '../tools/wasm.mjs';

// Exercise the public wasm32 C layout, including bytes just past each output.
export function check(name, path, open = openWasm) {
  const {api, base: start, bytes, close, pointer = Number} = open(path, 4096);
  const address = offset => pointer(start + offset);
  const base = address(0);
  const input = (s, at = 512) => [address(at), bytes.write(s, at)];
  const key = s => input(s, 256);
  const word = at => bytes.readUInt32LE(at);
  const slice = at => bytes.toString('utf8', 512 + word(at), 512 + word(at) + word(at + 4));
  const reset = () => bytes.fill(0xee, 0, 256);
  const guard = end => assert.equal(bytes.readUInt32LE(end), 0xeeeeeeee);

  const find = api[name + '_find_string'];
  reset();
  const json = input('{"note":"☀","songTitle":"Café\\n雪"}');
  assert.equal(find(...json, ...key('songTitle'), base, address(4)), 0);
  assert.equal(slice(0), 'Café\\n雪');
  guard(8);
  assert.equal(find(...json, ...key('missing'), base, address(4)), 1);
  assert.equal(find(...json, pointer(0), 0, base, address(4)), 4);
  assert.equal(find(...input('{"x":"bad\\q"}'), ...key('x'), base, address(4)), 2);
  assert.equal(find(...input('{"":"v"}'), ...key(''), base, address(4)), 0);
  assert.equal(slice(0), 'v');
  assert.equal(find(...input('{"xY":'), ...key('xY'), base, address(4)), 2);
  assert.equal(find(...input('{"xYmore":"wrong","雪":"good"}'), ...key('雪'), base, address(4)), 0);
  assert.equal(slice(0), 'good');
  guard(8);
  if (name === 'lab') return close();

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
    const next = () => api['melodica_' + kind + '_next'](...list, address(96), base);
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
      assert.equal(api['melodica_' + fn](...params, address(16), cap, base), cap < n ? 3 : 0, fn);
      assert.ok(word(0) <= cap);
      if (cap === n) assert.equal(word(0), n);
      assert.equal(bytes.toString('utf8', 16, 16 + word(0)), expected.slice(0, word(0)));
      guard(4);
      guard(16 + cap);
    }
  }
  close();
}
