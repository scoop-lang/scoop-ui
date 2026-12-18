#include <emscripten.h>
#include <stdbool.h>
#include <stdint.h>

// Keep the DOM connected between publications. Nodes are keyed by the
// provider, so retained focus and actions follow the same Scoop object.
EM_JS(void, web_node, (int64_t id, int64_t parent, int64_t order, int action, int focus), {
    const w = Module["scoopWindow"];
    if (!w.semantics) {
        const root = w.semantics = document.createElement("div");
        Object.assign(root.style, {position:"fixed", pointerEvents:"none", opacity:"0"});
        w.canvas.after(root);
        w.nodes = new Map();
        w.moves = new Set();
        w.place = () => {
            const r = w.rect();
            root.style.left = r.left + "px";
            root.style.top = r.top + "px";
        };
        w.place();
        w.listen(window,"scroll", w.place, true);
        const target = event => event.target.scoop;
        const act = e => {
            const n = target(e);
            if (n && n.action >= 0) {
                e.preventDefault();
                w.send(31,[Number(n.id),n.action]);
            }
        };
        root.addEventListener("click",act);
        root.addEventListener("keydown",e => {
            if (e.key === " " || e.key === "Enter") act(e);
            else w.key(e);
        });
        root.addEventListener("keyup",w.key);
        root.addEventListener("focusin",e => {
            if (w.editor === e.relatedTarget) return;
            w.send(6);
            const n = target(e);
            if (n && w.focused !== n.id) w.send(31,[Number(n.id),3]);
        });
        root.addEventListener("focusout",e => {
            if (!w.inside(e.relatedTarget)) w.send(6);
        });
    }
    let el = w.nodes.get(id);
    if (!el) {
        el = document.createElement("div");
        Object.assign(el.style, {position:"absolute", outline:"none"});
        w.nodes.set(id, el);
    }
    const old = el.scoop;
    old?.text?.remove();
    if (!old || old.parent !== parent || old.order !== order) w.moves.add(el);
    el.scoop = {id,parent,order,action};
    for (const attr of el.getAttributeNames()) {
        if (attr === "role" || attr.startsWith("aria-")) el.removeAttribute(attr);
    }
    el.tabIndex = focus || action >= 0 ? 0 : -1;
});

void scoop_window_web_node(int64_t id, int64_t parent, int64_t order, int action, bool focus) {
    web_node(id, parent, order, action, focus);
}

EM_JS(void, web_attribute, (int64_t id, const uint8_t *key, int size, const uint8_t *value, int n), {
    const el=Module["scoopWindow"].nodes.get(id);
    const decoder=new TextDecoder();
    const name = decoder.decode(HEAPU8.subarray(key,key+size));
    const text = decoder.decode(HEAPU8.subarray(value,value+n));
    if (name === "textContent") {
        el.scoop.text = document.createTextNode(text);
        el.prepend(el.scoop.text);
    } else {
        el.setAttribute(name, text);
    }
});
void scoop_window_web_attribute(int64_t id, const uint8_t *key, int size,
                                const uint8_t *value, int n) {
    web_attribute(id,key,size,value,n);
}

EM_JS(void, web_bounds, (int64_t id, double x, double y, double width, double height), {
    const w = Module["scoopWindow"];
    const el = w.nodes.get(id);
    el.scoop.x = x;
    el.scoop.y = y;
    el.style.width = width+"px";
    el.style.height = height+"px";
    w.moves.add(el);
    for (const child of el.children) w.moves.add(child);
});
void scoop_window_web_bounds(int64_t id, double x, double y, double width, double height) {
    web_bounds(id,x,y,width,height);
}

EM_JS(void, web_publish, (int64_t focus), {
    const w=Module["scoopWindow"];
    if (!w.semantics) return;
    w.place();
    for (const el of w.moves) {
        const node = el.scoop;
        const parent = w.nodes.get(node.parent) || w.semantics;
        el.style.left = (node.x-(parent.scoop?.x || 0))+"px";
        el.style.top = (node.y-(parent.scoop?.y || 0))+"px";
        const before = Array.from(parent.children).find(sib =>
            sib !== el && (sib.scoop.order > node.order ||
                (sib.scoop.order === node.order && sib.scoop.id > node.id)));
        if (parent !== el.parentNode || el.nextElementSibling !== (before || null))
            parent.insertBefore(el, before || null);
    }
    w.moves.clear();
    const selected = w.nodes.get(focus);
    w.focused = focus;
    w.syncLabel?.();
    if (selected && w.inside(document.activeElement) && document.activeElement !== w.editor &&
        selected !== document.activeElement && selected.tabIndex >= 0)
        selected.focus({preventScroll:true});
});
void scoop_window_web_publish(int64_t focus) { web_publish(focus); }

EM_JS(void, web_remove, (int64_t id), {
    const w = Module["scoopWindow"];
    if (!id) {
        w.semantics?.remove();
        w.live?.remove();
        if (w.place) window.removeEventListener("scroll", w.place, true);
        w.semantics = w.nodes = w.moves = w.live = w.place = null;
    } else {
        const el = w.nodes?.get(id);
        if (el) { el.remove(); w.moves.delete(el); w.nodes.delete(id); }
    }
});
void scoop_window_web_remove(int64_t id) { web_remove(id); }

EM_JS(void, web_announce, (const uint8_t *bytes, int length, int assertive), {
    const w = Module["scoopWindow"];
    if (!w.live) {
        w.live = document.createElement("div");
        w.live.style.cssText = "position:fixed;clip-path:inset(100%);pointer-events:none";
        w.canvas.after(w.live);
    }
    w.live.setAttribute("aria-live", assertive ? "assertive" : "polite");
    w.live.textContent = new TextDecoder().decode(HEAPU8.subarray(bytes,bytes+length));
});
void scoop_window_web_announce(const uint8_t *bytes, int length, bool assertive) {
    web_announce(bytes,length,assertive);
}
