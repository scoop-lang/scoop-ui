#include <emscripten.h>
#include <stdbool.h>
#include <stdint.h>
#include "../software_keyboard.h"

typedef struct {
    int64_t connection, revision, after;
    const uint8_t *text;
    int64_t length, anchor, cursor, marked_start, marked_end;
} TextSnapshot;

// The textarea is the browser's IME client. The editor remains the only
// document owner and publishes an acknowledged UTF-8 snapshot after each edit.
EM_JS(void, setup_editor, (), {
    const w = Module["scoopWindow"];
    let generation = 0;
    const encoder = new TextEncoder();
    w.syncLabel = () => {
        if (w.editLabel) w.editLabel.removeAttribute("aria-hidden");
        w.editLabel = w.editor && w.nodes?.get(w.focused);
        if (w.editor) {
            const label = w.editLabel?.getAttribute("aria-label") || w.canvas.getAttribute("aria-label");
            w.editor.setAttribute("aria-label", label);
            w.editLabel?.setAttribute("aria-hidden","true");
        }
    };
    w.locate = () => {
        if (!w.editor) return;
        const r = w.rect();
        const [x,y,width,height] = w.caret || [0,0,1,16];
        Object.assign(w.editor.style, {left:r.left+x+"px",top:r.top+y+"px",
            width:Math.max(1,width)+"px",height:Math.max(1,height)+"px"});
    };
    const vk = navigator.virtualKeyboard;
    w.keyboardRect = () => {
        const k = vk?.boundingRect;
        if (!k) return [0,0,0,0,0];
        if (!(k.width > 0 && k.height > 0)) return [1,0,0,0,0];
        const r = w.rect();
        const x = Math.max(k.x,r.left), y = Math.max(k.y,r.top);
        const width = Math.min(k.x+k.width,r.left+r.width)-x;
        const height = Math.min(k.y+k.height,r.top+r.height)-y;
        return width > 0 && height > 0 ? [3,x-r.left,y-r.top,width,height] : [2,0,0,0,0];
    };
    let keyboard = w.keyboardRect();
    const locateInput = w.locate;
    w.locate = () => {
        locateInput();
        w.placeMenu?.();
        const next = w.keyboardRect();
        if (next.some((n,i) => n !== keyboard[i])) {
            keyboard = next;
            w.send(47);
        }
    };
    w.listen(window,"scroll", w.locate, true);
    if (vk) w.listen(vk,"geometrychange", w.locate);
    if (window.visualViewport) {
        const change = () => { w.resize(); w.locate(); w.place?.(); };
        w.listen(visualViewport,"resize",change);
        w.listen(visualViewport,"scroll",change);
    }
    w.enable = allowed => {
        if (!!w.editor === allowed) return;
        if (!allowed) {
            const current = w.editor;
            const focused = document.activeElement === current;
            w.editor = w.input = null;
            w.syncLabel();
            current.remove();
            if (focused && !w.closed) w.canvas.focus({preventScroll:true});
            w.send(41,[generation]);
            return;
        }
        const editor = w.editor = document.createElement("textarea");
        const id = ++generation;
        const input = w.input = {id, revision:-1, sequence:0, applied:0, composing:false, text:""};
        const active = () => w.input === input && !w.closed;
        editor.autocomplete = "off";
        editor.spellcheck = false;
        editor.tabIndex = -1;
        editor.style.cssText = "position:fixed;opacity:0;pointer-events:none;border:none;padding:0;font-size:16px;resize:none";
        w.canvas.after(editor);
        w.syncLabel();
        w.locate();
        const edit = (kind, data, start = -1, end = -1) => {
            if (active()) w.send(kind,[id,input.revision,++input.sequence,start,end],[data]);
        };
        const offset = position => {
            if (position < 0 || position > input.text.length ||
                (position && position < input.text.length &&
                 input.text.charCodeAt(position) >= 0xdc00 && input.text.charCodeAt(position) < 0xe000))
                return -1;
            return encoder.encode(input.text.slice(0,position)).length;
        };
        const syncSelection = () => {
            if (!active() || input.composing || editor.value !== input.text ||
                input.sequence !== input.applied || document.activeElement !== editor) return;
            const backwards = editor.selectionDirection === "backward";
            const anchor = backwards ? editor.selectionEnd : editor.selectionStart;
            const cursor = backwards ? editor.selectionStart : editor.selectionEnd;
            if (anchor === input.anchor && cursor === input.cursor) return;
            const a = offset(anchor), b = offset(cursor);
            if (a >= 0 && b >= 0) edit(44,"",a,b);
            else input.restore();
        };
        input.restore = () => {
            if (!active() || input.composing || input.revision < 0) return;
            if (editor.value !== input.text) editor.value = input.text;
            editor.setSelectionRange(Math.min(input.anchor,input.cursor),
                Math.max(input.anchor,input.cursor),input.anchor > input.cursor ? "backward" : "forward");
        };
        editor.addEventListener("select",syncSelection);
        editor.addEventListener("selectionchange",syncSelection);
        editor.addEventListener("compositionstart", () => {
            if (!active()) return;
            syncSelection();
            input.composing = true;
            input.committed = undefined;
        });
        editor.addEventListener("compositionupdate", e => {
            if (active() && input.composing && e.data) edit(42,e.data);
        });
        editor.addEventListener("compositionend", e => {
            if (!active() || !input.composing) return;
            input.composing = false;
            edit(e.data ? 43 : 42, e.data || "");
            const committed = input.committed = {text:e.data, revision:input.revision};
            queueMicrotask(() => {
                if (input.committed === committed) input.committed = undefined;
                input.restore();
            });
        });
        editor.addEventListener("beforeinput", e => {
            if (!active() || e.isComposing || input.composing) return;
            const committed = input.committed;
            input.committed = undefined;
            if (!e.cancelable || w.busy || input.sequence !== input.applied) return;
            switch (e.inputType) {
            case "insertText":
            case "insertFromComposition":
                if (!e.data) return;
                e.preventDefault();
                if (committed?.text === e.data && committed.revision === input.revision) return;
                syncSelection();
                edit(43,e.data);
                return;
            case "deleteContentBackward": w.send(46,[0]); break;
            case "deleteContentForward": w.send(46,[1]); break;
            case "insertParagraph":
            case "insertLineBreak": w.send(46,[2]); break;
            case "historyUndo": w.send(45,[8]); break;
            case "historyRedo": w.send(45,[9]); break;
            default: return;
            }
            e.preventDefault();
        });
        editor.addEventListener("input", e => {
            if (!active() || input.composing || e.isComposing) return;
            input.committed = undefined;
            if (input.sequence !== input.applied) { input.restore(); return; }
            // Non-cancellable autocomplete and mobile edits report the new
            // value. Replace just the changed scalar range in the old snapshot.
            const a = Array.from(input.text), b = Array.from(editor.value);
            let start=0, end=0;
            while (start < a.length && start < b.length && a[start] === b[start]) ++start;
            while (end < a.length-start && end < b.length-start &&
                   a[a.length-end-1] === b[b.length-end-1]) ++end;
            if (start+end !== a.length || a.length !== b.length)
                edit(43, b.slice(start,b.length-end).join(""),
                    encoder.encode(a.slice(0,start).join("")).length,
                    encoder.encode(a.slice(0,a.length-end).join("")).length);
            else syncSelection();
            input.restore();
        });
        editor.addEventListener("keydown",w.key);
        editor.addEventListener("keyup",w.key);
        editor.addEventListener("focus",w.focusChange);
        editor.addEventListener("blur", e => {
            if (active() && !w.inside(e.relatedTarget)) w.focusChange();
        });
        editor.focus({preventScroll:true});
        w.send(40,[id]);
    };
});

void scoop_window_web_setup_editor(void) { setup_editor(); }

EM_JS(void, allow, (int allowed), { Module["scoopWindow"].enable(!!allowed); });
int32_t scoop_window_ime_allowed(void *window, int32_t allowed) {
    allow(allowed);
    return 0;
}

EM_JS(int, publish_text, (int64_t connection, int64_t revision, int64_t after,
                          const uint8_t *text, int64_t size, int64_t anchor, int64_t cursor,
                          int64_t start, int64_t end), {
    const w=Module["scoopWindow"], s=w.input;
    if (!s || s.id !== Number(connection)) return 1;
    if (revision < s.revision || after < 0 || after > s.sequence || (after && after < s.applied)) return 2;
    const decode = new TextDecoder("utf-8",{fatal:true,ignoreBOM:true});
    const prefix = n => decode.decode(HEAPU8.subarray(text,text+Number(n)));
    const value=prefix(size);
    const a = prefix(anchor).length, c = prefix(cursor).length;
    if (s.revision === Number(revision) && (s.text !== value || s.anchor !== a ||
        s.cursor !== c || start !== s.start || end !== s.end)) return 2;
    s.revision=Number(revision);
    s.text=value;
    s.anchor=a;
    s.cursor=c;
    s.start=start;
    s.end=end;
    if (after) s.applied=Number(after);
    if (s.applied === s.sequence) s.restore();
    return 0;
});
int64_t scoop_window_publish_text(void *window, TextSnapshot data) {
    return publish_text(data.connection, data.revision, data.after, data.text, data.length,
                        data.anchor, data.cursor, data.marked_start, data.marked_end);
}

EM_JS(int, set_caret, (int64_t connection, int64_t revision, int available,
                       double x, double y, double width, double height), {
    const w=Module["scoopWindow"], s=w.input;
    if (connection && (!s || s.id !== Number(connection) || s.revision !== Number(revision)
        || s.sequence !== s.applied)) return 1;
    w.caret = available ? [x,y,width,height] : null;
    w.locate();
    return 0;
});
int64_t scoop_window_publish_text_caret(void *window, int64_t connection, int64_t revision,
                                        bool available, double x, double y, double width, double height) {
    return set_caret(connection,revision,available,x,y,width,height);
}
int64_t scoop_window_clear_ime_caret(void *window) {
    return set_caret(0,0,0,0,0,0,0);
}
int64_t scoop_window_ime_caret(void *window,double x,double y,double width,double height) {
    return set_caret(0,0,1,x,y,width,height);
}

EM_JS(int, purpose, (int64_t connection, int code), {
    const w = Module["scoopWindow"];
    if (!w.input || w.input.id !== Number(connection)) return -4;
    w.editor.inputMode = ["text","numeric","decimal","email","url","tel","text","search"][code];
    w.editor.autocomplete = ["off","off","off","email","url","tel","off","off"][code];
    return 0;
});
int64_t scoop_window_text_purpose(void *window,int64_t connection,int purpose_code) {
    return purpose(connection,purpose_code);
}

EM_JS(int, keyboard_request, (int64_t connection, int visible), {
    const w=Module["scoopWindow"];
    if (!w.input || w.input.id !== Number(connection)) return -4;
    const keyboard = navigator.virtualKeyboard;
    if (!keyboard) return -1;
    try {
        if (visible) keyboard.show();
        else keyboard.hide();
        return 0;
    } catch { return 1; }
});
int64_t scoop_window_keyboard_request(void *window,int64_t connection,int visible,void *input) {
    return keyboard_request(connection,visible);
}
EM_JS(int, keyboard_state, (double *bounds), {
    const [status,x,y,width,height] = Module["scoopWindow"].keyboardRect();
    HEAPF64.set([x,y,width,height], bounds/8);
    return status;
});
SWSoftwareKeyboard scoop_window_keyboard_state(void *window) {
    double bounds[4];
    int status = keyboard_state(bounds);
    return (SWSoftwareKeyboard){status,bounds[0],bounds[1],bounds[2],bounds[3]};
}
