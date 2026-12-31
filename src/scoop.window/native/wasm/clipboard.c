#include <emscripten.h>
#include <stdint.h>
#include <stdlib.h>

EM_JS(void, setup_clipboard, (), {
    const w = Module["scoopWindow"];
    w.command = (code, menu) => {
        const send = () => w.send(menu ? 30 : 45,[code]);
        const cut = code === 4;
        if ((!cut && code !== 6) || w.clipboard) { send(); return; }
        const client = w.input, active = w.menu, revision = client?.revision;
        const sequence = client?.sequence, request = w.clipboardRequest = {};
        const valid = () => !w.closed && request === w.clipboardRequest &&
            client === w.input && active === w.menu && revision === client?.revision &&
            sequence === client?.sequence && !client?.composing && w.hasFocus();
        const fail = () => {
            if (!valid()) return;
            if (menu) w.send(30,[0]);
            w.canvas.dispatchEvent(new CustomEvent("scoopclipboarderror",{detail:cut ? "write" : "read"}));
        };
        if (cut) {
            if (!client || client.anchor === client.cursor || !navigator.clipboard?.writeText ||
                !(w.commands & 1) || client.applied !== sequence) { fail(); return; }
            const text = client.text.slice(Math.min(client.anchor,client.cursor), Math.max(client.anchor,client.cursor));
            let writing;
            try { writing = navigator.clipboard.writeText(text); }
            catch (_) { fail(); return; }
            writing.then(() => {
                if (!valid() || !(w.commands & 1)) return;
                w.written = text;
                try { send(); } finally { w.written = undefined; }
            }, fail);
            return;
        }
        if (!navigator.clipboard?.readText) { fail(); return; }
        let reading;
        try { reading = navigator.clipboard.readText(); }
        catch (_) { fail(); return; }
        reading.then(text => {
            if (!valid()) return;
            w.clipboard = new Map([["text/plain",text]]);
            try { send(); } finally { w.clipboard = null; }
        },fail);
    };
    w.listen(document,"pointerdown",e => {
        if (w.menu && !w.menu.contains(e.target)) w.send(30,[0]);
    },true);
    w.listen(w.canvas,"contextmenu", e => { if (w.menu) e.preventDefault(); });
    for (const [type,code] of [["cut",4],["copy",5],["paste",6]]) {
        w.listen(document, type, e => {
            if (w.elements?.owns(document.activeElement) ||
                !w.inside(document.activeElement) || !(w.commands & (1 << (code-4)))) return;
            if (!e.clipboardData) return;
            e.preventDefault();
            w.clipboard = e.clipboardData;
            try { w.command(code,false); } finally { w.clipboard = null; }
        });
    }
});
void scoop_window_web_setup_clipboard(void) { setup_clipboard(); }

EM_JS(void, set_commands, (int flags), { Module["scoopWindow"].commands = flags; });
void scoop_window_text_commands(void *window,int flags) { set_commands(flags); }

typedef struct { uint8_t *bytes; int64_t length, error; } ClipboardText;
typedef struct { void *writer; int64_t error; } Created;

EM_JS(int, read_clipboard, (const uint8_t *name, int size, uint8_t *out), {
    const w = Module["scoopWindow"];
    const type = new TextDecoder().decode(HEAPU8.subarray(name,name+size));
    const event = w.clipboard;
    if (!event) return -2;
    if (!type.startsWith("text/")) return -1;
    const text = event instanceof Map ? event.get(type) :
        event.types.includes(type) ? event.getData(type) : undefined;
    if (text === undefined) return -1;
    const bytes = new TextEncoder().encode(text);
    if (out) HEAPU8.set(bytes,out);
    return bytes.length;
});
ClipboardText scoop_window_clipboard_read(const uint8_t *name,int64_t size) {
    int n = read_clipboard(name, size, NULL);
    if (n < 0) return (ClipboardText){NULL,0,n == -1 ? 0 : n};
    uint8_t *p = malloc(n ? n : 1);
    if (!p) return (ClipboardText){NULL,0,1};
    read_clipboard(name,size,p);
    return (ClipboardText){p,n,0};
}
void scoop_window_clipboard_release(uint8_t *p) { free(p); }

EM_JS(void, writer_new, (void *writer), {
    const w = Module["scoopWindow"];
    if (!w.writers) w.writers = new Map();
    w.writers.set(writer,new Map());
});
Created scoop_window_clipboard_create(void) {
    void *writer=malloc(1);
    if (writer) writer_new(writer);
    return (Created){writer,writer ? 0 : 1};
}
EM_JS(void, writer_add, (void *writer, const uint8_t *type, int n, const uint8_t *text, int m), {
    const decoder = new TextDecoder("utf-8",{ignoreBOM:true});
    Module["scoopWindow"].writers.get(writer).set(decoder.decode(HEAPU8.subarray(type,type+n)),
        decoder.decode(HEAPU8.subarray(text,text+m)));
});
int64_t scoop_window_clipboard_add(void *writer,const uint8_t *type,int64_t n,
                                   const uint8_t *text,int64_t m) {
    writer_add(writer,type,n,text,m);
    return 0;
}

EM_JS(int, writer_send, (void *writer), {
    const w=Module["scoopWindow"];
    const formats=w.writers.get(writer);
    if (w.written !== undefined) return formats.get("text/plain") === w.written ? 0 : -2;
    if (w.clipboard?.setData) {
        try {
            for (const [type,text] of formats) w.clipboard.setData(type,text);
            return 0;
        } catch { return -2; }
    }
    if (!navigator.clipboard?.writeText || !formats.has("text/plain")) return -2;
    const client=w.input;
    let writing;
    try { writing = navigator.clipboard.writeText(formats.get("text/plain")); }
    catch (_) { return -2; }
    writing.catch(() => {
        if (!w.closed && w.input===client)
            w.canvas.dispatchEvent(new CustomEvent("scoopclipboarderror",{detail:"write"}));
    });
    return 0;
});
int64_t scoop_window_clipboard_write(void *writer,void *app) { return writer_send(writer); }

EM_JS(void, writer_release, (void *writer), { Module["scoopWindow"].writers.delete(writer); });
void scoop_window_clipboard_destroy(void *writer) { writer_release(writer); free(writer); }

// Browsers expose no independent PRIMARY selection.
typedef struct { int64_t generation, error; } PrimaryClaim;
int scoop_window_primary_flags(void *app) { return 0; }
ClipboardText scoop_window_primary_read(void *app) { return (ClipboardText){0}; }
PrimaryClaim scoop_window_primary_claim(void *app,const uint8_t *text,int64_t n) {
    return (PrimaryClaim){0};
}
int scoop_window_primary_current(void *app,int64_t generation) { return 0; }
int64_t scoop_window_primary_release(void *app,int64_t generation) {
    return generation ? -1 : 0;
}
