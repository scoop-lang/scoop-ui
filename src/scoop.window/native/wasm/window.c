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
    w.semantics?.contains(node) || w.menu?.contains(node) || !!w.elements?.owns(node));
  const attrs = ["tabindex", "aria-label"].map(k => [k, canvas.getAttribute(k)]);
  const oldTouch = canvas.style.touchAction, oldCursor = canvas.style.cursor;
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
  const resize = w.resize = () => {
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
    w.elements?.close();
    w.editor?.remove();
    w.semantics?.remove();
    w.live?.remove();
    w.menu?.remove();
    w.preview?.remove();
    w.releasePointers?.();
    canvas.style.cursor = oldCursor;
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
  for (const [query, kind] of [["prefers-color-scheme: dark", 1], ["prefers-reduced-motion: reduce", 2]])
    listen(matchMedia("(" + query + ")"), "change", () => send(9,[kind]));
  const flags = e => (+e.shiftKey) | (+e.ctrlKey << 1) | (+e.altKey << 2) |
                    (+e.metaKey << 3) | (+!!e.getModifierState?.("CapsLock") << 4);
  const active = new Map();
  let lastClick, hover;
  w.cursor = "";
  w.updateCursor = () => {
    if (!hover || disposed) { canvas.style.cursor = oldCursor; return; }
    let icon = w.cursor;
    if (!icon && w.nodes) {
      for (const el of w.nodes.values()) {
        const n = el.scoop;
        if (hover.x >= n.x && hover.y >= n.y && hover.x < n.x+n.width &&
            hover.y < n.y+n.height && el.getAttribute("aria-disabled") !== "true" &&
            (el === w.editLabel || el.getAttribute("aria-hidden") !== "true")) {
          if (el.getAttribute("role") === "textbox") icon = "text";
          else if (n.capabilities & (1|2|16384|32768)) icon = "pointer";
        }
      }
    }
    canvas.style.cursor = w.cursorHidden ? "none" : w.dragging ? "grabbing" : (icon || oldCursor);
  };
  w.beginDrag = () => { lastClick = undefined; w.dragging = true; w.updateCursor(); };
  const release = id => {
    active.delete(id);
    if (canvas.hasPointerCapture(id)) canvas.releasePointerCapture(id);
  };
  const cancel = (id, focus) => {
    const down = active.get(id);
    if (!down) return;
    release(id);
    if (!down.source) { lastClick = hover = undefined; w.updateCursor(); }
    send(15,[0,0,0,0,0,0,0,0,id,down.source,0,+focus]);
  };
  const cancelAll = () => {
    for (const id of active.keys()) cancel(id, true);
    lastClick = hover = undefined;
    w.updateCursor();
  };
  w.releasePointers = () => { for (const id of active.keys()) release(id); };
  let windowActive = document.hasFocus();
  w.hasFocus = () => windowActive && !document.hidden && w.inside(document.activeElement);
  let focused = w.hasFocus();
  w.focusChange = () => {
    const next = w.hasFocus();
    if (next === focused) return;
    focused = next;
    if (!next) cancelAll();
    send(6);
  };
  listen(document,"visibilitychange",() => {
    if (document.hidden) { cancelAnimationFrame(raf); raf = undefined; cancelAll(); }
    else { windowActive = document.hasFocus(); resize(); }
    w.focusChange();
    send(5);
  });
  listen(window,"blur",() => { windowActive = false; cancelAll(); w.focusChange(); });
  listen(window,"focus",() => { windowActive = true; w.focusChange(); });
  listen(canvas,"focus",w.focusChange);
  listen(canvas,"blur",e => { if (!w.inside(e.relatedTarget)) w.focusChange(); });
  const pointer = (kind,e) => {
    // Drawable children keep trusted pointer and editing events. Transparent
    // input shields, and captured sequences started on the canvas, stay here.
    if (!active.has(e.pointerId) && w.elements?.route(kind, e)) return;
    const r = w.rect(), x = e.clientX-r.left, y = e.clientY-r.top;
    const source = e.pointerType==="touch" ? 1 : e.pointerType==="pen" ? 2 : 0;
    const id = e.pointerId;
    let down = active.get(id);
    if (!source && kind !== 16) {
      if (lastClick && Math.hypot(x-lastClick.x,y-lastClick.y)>4) lastClick = undefined;
      hover = kind === 14 ? undefined : {x,y};
      w.updateCursor();
    }
    if (kind === 10) {
      e.preventDefault();
      if (w.elements?.owns(document.activeElement) || !w.inside(document.activeElement)) canvas.focus({preventScroll:true});
      if (down) cancel(id,false);
      const time = e.timeStamp;
      const consecutive = !source && lastClick && lastClick.button === e.button &&
        time >= lastClick.time && time-lastClick.time <= 500;
      down = {x,y,source,button:e.button,time,count:consecutive ? lastClick.count+1 : 1};
      lastClick = source ? undefined : down;
      active.set(id,down);
      try { canvas.setPointerCapture(id); }
      catch (_) { /* Uncaptured sequences are terminated on leave. */ }
    } else if (kind === 11) {
      if (!down) return;
      release(id);
    } else if (kind === 14 && down && !canvas.hasPointerCapture(id)) {
      cancel(id,false);
    } else if (source === 2 && !down && kind === 12 && !e.buttons) {
      kind = 18; // In-range pen motion has no contact lifetime.
    } else if (source && !down) return;
    send(kind,[x,y,flags(e),e.button,down?.count,e.deltaX,e.deltaY,e.deltaMode,id,source,e.pressure,
               +(down?.button === 0 && !!(e.buttons & 1)),e.tiltX,e.tiltY,
               +(e.button===5 || down?.button===5 || !!(e.buttons & 32)),
               +(Number.isFinite(e.tiltX) && Number.isFinite(e.tiltY))],[],kind === 16 ? e : undefined);
  };
  ["pointerdown","pointerup","pointermove","pointerenter","pointerleave"].forEach((name,i) =>
    listen(canvas,name,e => pointer(i+10,e)));
  for (const name of ["lostpointercapture","pointercancel"])
    listen(canvas,name,e => cancel(e.pointerId,false));
  listen(canvas,"wheel",e => {
    if (e.cancelable && !e.ctrlKey && !e.metaKey && !w.busy && w.deliver) pointer(16,e);
  });
  w.key = e => {
    if (w.elements?.owns(e.target) && e.key !== "Escape") return;
    if (e.isComposing || w.input?.composing) return;
    if (w.dragging && e.type === "keydown" && e.key === "Escape") {
      e.preventDefault(); send(17); return;
    }
    if (w.menu && e.key==="Escape") { e.preventDefault(); send(30,[0]); return; }
    if (e.type==="keydown" && w.editor && !w.elements?.owns(e.target)) {
      if (["ArrowLeft","ArrowRight","ArrowUp","ArrowDown","Home","End",
           "Backspace","Delete","Enter"].includes(e.key) ||
          ((e.ctrlKey || e.metaKey) && ["a","z","y"].includes(e.key.toLowerCase())))
        e.preventDefault();
    }
    send(e.type === "keydown" ? 20 : 21,[flags(e),e.location,+e.repeat],[e.key,e.code],e);
  };
  listen(canvas,"keydown",w.key);
  w.routePointer = pointer;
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
    case -6: return +w.hasFocus();
    case -7: return +document.hidden;
    case -8: return +matchMedia("(prefers-color-scheme: dark)").matches;
    case -9: return +/Mac|iPhone|iPad/.test(navigator.platform);
    case -11: return navigator.maxTouchPoints ?? -1;
    case -10: return +matchMedia("(prefers-reduced-motion: reduce)").matches;
    default: return +w.fields[key] || 0;
  }
});
double scoop_window_web_field(int key) { return window_field(key); }

EM_JS(void, element_accepted, (), {
  const reply = Module["scoopWindow"].keyEvent;
  if (reply) reply.accepted = true;
});
void scoop_window_web_element_accepted(void) { element_accepted(); }

EM_JS(int, window_string, (int key, uint8_t *dst), {
  const bytes = new TextEncoder().encode(Module["scoopWindow"].strings[key] || "");
  if (dst) HEAPU8.set(bytes,dst);
  return bytes.length;
});
int scoop_window_web_string(int key, uint8_t *dst) { return window_string(key, dst); }

EM_JS(void, prevent_key_default, (), {
  const event = Module["scoopWindow"].keyEvent;
  if (event?.type === "keydown" || event?.type === "keyup") event.preventDefault();
});
void scoop_window_web_prevent_key_default(void) { prevent_key_default(); }

EM_JS(void, prevent_wheel_default, (), {
  const event = Module["scoopWindow"].keyEvent;
  if (event?.type === "wheel") event.preventDefault();
});
void scoop_window_web_prevent_wheel_default(void) { prevent_wheel_default(); }

EM_JS(void, cursor_update, (int icon, int visible), {
  const w = Module["scoopWindow"];
  if (icon >= 0) w.cursor = ["","text","crosshair","pointer","grab","grabbing",
                             "not-allowed","ew-resize","ns-resize"][icon];
  if (visible >= 0) w.cursorHidden = !visible;
  w.updateCursor();
});
int64_t scoop_window_cursor_icon(void *owner, int icon) {
  cursor_update(icon, -1);
  return 0;
}
int64_t scoop_window_cursor_visible(void *owner, int visible) {
  cursor_update(-1, visible);
  return 0;
}
