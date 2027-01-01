#include <stdint.h>
#include <emscripten.h>

typedef int (*Callback)(void *);

// Own only the rendezvous until main claims it. Subsequent traffic is instance-local.
EM_JS(int, bridge_claim, (const uint8_t *key, int len), {
  const token = new TextDecoder().decode(HEAPU8.subarray(key, key+len));
  const pending = globalThis[Symbol.for("scoop.js.pending.v1")];
  const port = pending?.get(token);
  if (!port) return 0;
  pending.delete(token);
  Module["scoopBridge"] = {port, bytes: new TextEncoder().encode(port.initial())};
  return 1;
});

EM_JS(void, bridge_listen, (Callback receive, void *context), {
  const h = Module["scoopWindow"], b = Module["scoopBridge"];
  const encoder = new TextEncoder();
  b.port.listen(data => {
    if (!b.closed && !h.closed) h.deliver(() => {
      b.bytes = encoder.encode(data);
      try { return wasmTable.get(receive)(context); }
      finally { b.bytes = null; }
    });
  });
});

// Windowed applications already have an owner. Only a headless service installs these hooks.
EM_JS(void, bridge_keep, (Callback retire, void *context), {
  const h = Module["scoopWindow"];
  if (h.retire) throw new Error("duplicate host owner");
  h.retire = () => wasmTable.get(retire)(context);
  h.detach = () => { h.closed = true; };
});

EM_JS(int, bridge_read, (uint8_t *dst), {
  const b = Module["scoopBridge"];
  const size = b.bytes.length;
  if (dst) { HEAPU8.set(b.bytes, dst); b.bytes = null; }
  return size;
});

EM_JS(void, bridge_write, (const uint8_t *src, int len), {
  const b = Module["scoopBridge"];
  if (!b.closed) b.port.receive(new TextDecoder().decode(HEAPU8.subarray(src, src+len)));
});

EM_JS(void, bridge_disconnect, (), {
  const b = Module["scoopBridge"];
  b.closed = true;
  b.port = null;
  b.bytes = null;
});

int scoop_js_claim(const uint8_t *s, int n) { return bridge_claim(s, n); }
void scoop_js_listen(Callback f, void *ctx) { bridge_listen(f, ctx); }
void scoop_js_keep(Callback f, void *ctx) { bridge_keep(f, ctx); }
int scoop_js_read(uint8_t *dst) { return bridge_read(dst); }
void scoop_js_write(const uint8_t *s, int n) { bridge_write(s, n); }
void scoop_js_disconnect(void) { bridge_disconnect(); }
