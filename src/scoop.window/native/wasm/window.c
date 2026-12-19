#include <emscripten.h>
#include <stdint.h>
#include <stdlib.h>

typedef int (*Dispatch)(void *, int);
typedef int (*Retire)(void *);

EM_JS(int, window_bind, (Dispatch entry, void *context, Retire retire, void *observer,
                         const uint8_t *title, int title_size), {
  const w = Module["scoopWindow"];
  const canvas = w.canvas;
  const owner = Symbol.for("scoop.window.owner");
  if (typeof HTMLCanvasElement === "undefined" || !(canvas instanceof HTMLCanvasElement) ||
      canvas.ownerDocument !== document || w.retire || canvas[owner]) return 0;
  const abort = new AbortController();
  const listen = (node, name, fn, capture=false) =>
    node.addEventListener(name, fn, {signal: abort.signal, capture});
  w.inside = node => !!node && (node === canvas || node === w.editor ||
    w.semantics?.contains(node) || w.menu?.contains(node));
  const attrs = ["tabindex", "aria-label"].map(k => [k, canvas.getAttribute(k)]);
  const oldTouch = canvas.style.touchAction;
  let raf, timer, ratio, disposed = false, pending = false;
  const send = (kind, args = [], strings = [], keyEvent) => {
    if (disposed) return;
    // Moving between displays can change the ratio before resize or media
    // listeners run. Update the geometry before the next input or frame.
    if (kind && (window.devicePixelRatio || 1) !== w.scale) watchScale();
    const deliver = () => {
      if (disposed) return;
      w.busy = true;
      try { w.deliver(() => {
        w.fields = args;
        w.strings = strings;
        w.keyEvent = keyEvent;
        try { return wasmTable.get(entry)(context, kind); }
        finally { w.fields = w.strings = []; w.keyEvent = undefined; }
      }); } finally { w.busy = false; }
    };
    if (w.busy || !w.deliver) { queueMicrotask(deliver); return; }
    deliver();
  };
  w.send = send;
  w.listen = listen;
  w.fields = [];
  w.strings = [];
  w.retire = () => wasmTable.get(retire)(observer);
  w.wake = () => {
    if (disposed || pending) return;
    pending = true;
    queueMicrotask(() => { pending = false; send(1); });
  };
  w.deadline = seconds => {
    clearTimeout(timer);
    if (seconds >= 0 && !disposed)
      timer = setTimeout(() => send(2), Math.min(2147483647, Math.ceil(seconds * 1000)));
  };
  w.requestFrame = () => {
    if (!disposed && !document.hidden && !w.glLost && !raf && canvas.width && canvas.height)
      raf = requestAnimationFrame(() => { raf = undefined; send(3); });
  };
  // Window positions, IME and accessibility all use the content box.
  w.rect = () => {
    const bounds = canvas.getBoundingClientRect();
    const style = getComputedStyle(canvas);
    const inset = side => parseFloat(style["border" + side + "Width"]) +
      parseFloat(style["padding" + side]);
    const left = inset("Left"), top = inset("Top");
    return {left: bounds.left + left, top: bounds.top + top,
            width: Math.max(0, bounds.width - left - inset("Right")),
            height: Math.max(0, bounds.height - top - inset("Bottom"))};
  };
  const resize = () => {
    const rect = w.rect();
    const scale = window.devicePixelRatio || 1;
    if (scale === w.scale && rect.width === w.width && rect.height === w.height) return;
    w.scale = scale;
    w.width = rect.width;
    w.height = rect.height;
    const width = Math.ceil(rect.width * scale), height = Math.ceil(rect.height * scale);
    if (canvas.width !== width) canvas.width = width;
    if (canvas.height !== height) canvas.height = height;
    w.locate?.();
    w.place?.();
    if (w.ready) send(4);
  };
  const watchScale = () => {
    ratio?.removeEventListener("change", watchScale);
    resize();
    ratio = matchMedia("(resolution: " + w.scale + "dppx)");
    ratio.addEventListener("change", watchScale);
  };
  const observerSize = new ResizeObserver(resize);
  w.detach = () => {
    disposed = w.closed = true;
    delete canvas[owner];
    // A trap can bypass native teardown. Do not retain the old SDK registry
    // through the element, or unlink a later owner's registration.
    const registered = canvas.GLctxObject;
    if (w.webgl && registered) queueMicrotask(() => {
      if (canvas.GLctxObject === registered) delete canvas.GLctxObject;
    });
    abort.abort();
    clearTimeout(timer);
    cancelAnimationFrame(raf);
    observerSize.disconnect();
    ratio?.removeEventListener("change", watchScale);
    w.editor?.remove();
    w.semantics?.remove();
    w.live?.remove();
    w.menu?.remove();
    w.preview?.remove();
    canvas.style.touchAction = oldTouch;
    for (const [k,v] of attrs) {
      if (v === null) canvas.removeAttribute(k);
      else canvas.setAttribute(k,v);
    }
  };
  canvas[owner] = true;
  canvas.tabIndex = 0;
  canvas.setAttribute("aria-label", new TextDecoder().decode(HEAPU8.subarray(title, title+title_size)));
  canvas.style.touchAction = "none";
  watchScale();
  observerSize.observe(canvas);
  listen(window,"resize",resize);
  listen(document,"visibilitychange",() => {
    if (document.hidden) { cancelAnimationFrame(raf); raf = undefined; }
    else resize();
    send(5);
  });
  listen(canvas,"webglcontextlost",e => {
    if (w.activeRenderer !== "webgl2") return;
    e.preventDefault();
    if (w.glLost) return;
    w.glLost = true;
    cancelAnimationFrame(raf);
    raf = undefined;
    send(7);
  });
  listen(canvas,"webglcontextrestored",() => {
    if (!w.glLost) return;
    w.glLost = false;
    resize();
    send(8);
  });
  listen(canvas,"focus",() => send(6));
  listen(canvas,"blur",e => { if (!w.inside(e.relatedTarget)) send(6); });
  const flags = e => (+e.shiftKey) | (+e.ctrlKey << 1) | (+e.altKey << 2) |
                    (+e.metaKey << 3) | (+!!e.getModifierState?.("CapsLock") << 4);
  const pointer = (kind,e) => {
    const r = w.rect();
    if (kind===10) {
      // Let Scoop choose the focus target. Native mousedown otherwise moves
      // focus back to the canvas after dispatch has opened the IME client.
      e.preventDefault();
      if (!w.inside(document.activeElement)) canvas.focus({preventScroll:true});
      canvas.setPointerCapture(e.pointerId);
    }
    send(kind,[e.clientX-r.left,e.clientY-r.top,flags(e),e.button,e.detail,
               e.deltaX,e.deltaY,e.deltaMode,e.pointerId,e.pointerType==="touch" ? 1 : e.pointerType==="pen" ? 2 : 0,e.pressure]);
  };
  ["pointerdown","pointerup","pointermove","pointerenter","pointerleave","pointercancel","wheel"].forEach((name,i) => {
    listen(canvas,name,e => {
      if (name==="wheel") e.preventDefault();
      pointer(i+10,e);
    });
  });
  listen(canvas,"lostpointercapture", e => { if (e.buttons) pointer(15,e); });
  w.key = e => {
    if (e.isComposing || w.input?.composing) return;
    if (w.menu && e.key==="Escape") { e.preventDefault(); send(30,[0]); return; }
    if (e.type==="keydown" && w.editor) {
      if (["ArrowLeft","ArrowRight","ArrowUp","ArrowDown","Home","End",
           "Backspace","Delete","Enter"].includes(e.key) ||
          ((e.ctrlKey || e.metaKey) && ["a","z","y"].includes(e.key.toLowerCase())))
        e.preventDefault();
    }
    send(e.type === "keydown" ? 20 : 21,[flags(e),e.location,+e.repeat],[e.key,e.code],e);
  };
  listen(canvas,"keydown",w.key);
  listen(canvas,"keyup",w.key);
  w.ready=true;
  queueMicrotask(() => send(0));
  return 1;
});

void scoop_window_web_setup_editor(void);
void scoop_window_web_setup_clipboard(void);

int scoop_window_web_bind(Dispatch entry, void *context, Retire retire,
                          void *observer, const uint8_t *title, int size) {
  if (!window_bind(entry, context, retire, observer, title, size)) return 0;
  scoop_window_web_setup_editor();
  scoop_window_web_setup_clipboard();
  return 1;
}

EM_JS(void, window_wake, (), { Module["scoopWindow"].wake(); });
void scoop_window_application_wake(void *app) { window_wake(); }
EM_JS(void, window_deadline, (double seconds), { Module["scoopWindow"].deadline(seconds); });
void scoop_window_application_deadline(void *app, double seconds) { window_deadline(seconds); }
EM_JS(void, window_frame, (), { Module["scoopWindow"].requestFrame(); });
void scoop_window_web_frame(void) { window_frame(); }

EM_JS(double, window_field, (int key), {
  const w = Module["scoopWindow"];
  switch (key) {
    case -1: return w.scale;
    case -2: return w.width;
    case -3: return w.height;
    case -4: return w.canvas.width;
    case -5: return w.canvas.height;
    case -6: return +w.inside(document.activeElement);
    case -7: return +document.hidden;
    case -8: return +matchMedia("(prefers-color-scheme: dark)").matches;
    case -9: return +/Mac|iPhone|iPad/.test(navigator.platform);
    case -10: return +matchMedia("(prefers-reduced-motion: reduce)").matches;
    default: return +w.fields[key] || 0;
  }
});
double scoop_window_web_field(int key) { return window_field(key); }

EM_JS(int, window_string, (int key, uint8_t *dst), {
  const bytes = new TextEncoder().encode(Module["scoopWindow"].strings[key] || "");
  if (dst) HEAPU8.set(bytes,dst);
  return bytes.length;
});
int scoop_window_web_string(int key, uint8_t *dst) { return window_string(key, dst); }

EM_JS(void, prevent_key_default, (), {
  Module["scoopWindow"].keyEvent?.preventDefault();
});
void scoop_window_web_prevent_key_default(void) { prevent_key_default(); }
