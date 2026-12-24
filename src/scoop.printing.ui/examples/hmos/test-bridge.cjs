// Exercise the real ArkTS module using simulated file and PrintTask adapters.
const assert = require('node:assert/strict');
const { readFileSync } = require('node:fs');
const { join } = require('node:path');
const { runInNewContext } = require('node:vm');
const ts = require(join(process.env.OHOS_SDK, 'ets/build-tools/ets-loader/node_modules/typescript'));
const source = readFileSync(join(__dirname, 'PrintBridge.ets'), 'utf8');
const compiled = ts.transpileModule(source, {
  compilerOptions: { target: ts.ScriptTarget.ES2021, module: ts.ModuleKind.CommonJS }
}).outputText;
const flush = () => new Promise(resolve => setImmediate(resolve));

function harness(options = {}) {
  const events = [], trace = [], listeners = new Map();
  const task = {
    on(name, fn) {
      if (name === options.rejectObserver) throw Error('observer unavailable');
      listeners.set(name, fn);
    },
    off(name, fn) {
      if (listeners.get(name) === fn) listeners.delete(name);
    }
  };
  const modules = {
    '@kit.ArkTS': {util: {generateRandomUUID: () => 'test'}},
    '@kit.CoreFileKit': {
      fileUri: {getUriFromPath: path => 'file://' + path},
      fileIo: {
        OpenMode: {CREATE:1, WRITE_ONLY:2, TRUNC:4, NOFOLLOW:8},
        open: async () => ({fd:2}),
        write: async (_fd, bytes) => {
          trace.push('write:' + bytes.byteLength);
          return options.badWrite ? 0 : Math.min(2, bytes.byteLength);
        },
        close: async () => trace.push('close'),
        unlink: async () => trace.push('unlink')
      }
    },
    '@kit.BasicServicesKit': {print: {print: async ([uri]) => {
      assert.match(uri, /^file:\/\/\/private\/scoop-print-test\.pdf$/);
      trace.push('print');
      if (options.deny) throw {code:201};
      return task;
    }}}
  };
  const exports = {};
  runInNewContext(compiled, {exports, require: name => modules[name], canIUse: () => !options.unsupported});
  const host = new exports.PrintBridge({filesDir:'/private'}, (token, status) => events.push([token,status]));
  host.dispatch(99, new ArrayBuffer(3));
  return {events, trace, listeners, host};
}

(async () => {
  const a = harness();
  await flush();
  assert.deepEqual(a.trace, ['write:3','write:1','close','print']);
  assert.deepEqual(a.events, []);
  const late = a.listeners.get('cancel');
  a.listeners.get('block')();
  assert.deepEqual(a.events, [[99,0]]);
  a.host.dispatch(99);
  assert.equal(a.listeners.size, 4);
  a.listeners.get('succeed')();
  late();
  assert.deepEqual(a.events, [[99,0],[99,1]]);
  assert.equal(a.trace.at(-1), 'unlink');
  assert.equal(a.listeners.size, 0);

  const b = harness();
  b.host.dispatch(99);
  await flush();
  assert.deepEqual(b.events, [[99,2]]);
  assert.equal(b.trace.includes('print'), false);

  const c = harness();
  await flush();
  c.host.close();
  assert.equal(c.trace.at(-1), 'print');
  c.listeners.get('fail')();
  assert.deepEqual(c.events, []);
  assert.equal(c.trace.at(-1), 'unlink');
  assert.equal(c.listeners.size, 0);

  for (const [settings, expected] of [
    [{badWrite:true},6], [{deny:true},4], [{unsupported:true},5], [{rejectObserver:'cancel'},7]
  ]) {
    const d = harness(settings);
    await flush();
    assert.deepEqual(d.events, [[99,expected]]);
    assert.equal(d.listeners.size, 0);
    if (expected === 7) assert.equal(d.trace.at(-1), 'print');
  }
  console.log('PrintBridge: all 7 cases passed');
})().catch(error => { console.error(error); process.exitCode = 1; });
