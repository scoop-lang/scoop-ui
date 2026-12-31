#include <emscripten.h>
#include <stdint.h>

// Only one modal picker can own focus. Stale handles may never close a newer picker.
EM_JS(int, component_picker_begin, (const uint8_t *label, int length, int required), {
    const key = "scoopComponentPicker";
    const old = Module[key];
    old?.dialog.remove();
    const id = (Module["scoopPickerId"] || 0) + 1;
    Module["scoopPickerId"] = id;
    const dialog = document.createElement("dialog");
    const title = document.createElement("label");
    const select = document.createElement("select");
    const cancel = document.createElement("button");
    const state = Module[key] = { id, dialog, select, result: -2 };
    dialog.style.cssText = "max-width:90vw;border:1px solid ButtonBorder;border-radius:12px;padding:16px;font:16px system-ui;color-scheme:light dark";
    title.textContent = new TextDecoder().decode(HEAPU8.subarray(label,label+length));
    dialog.setAttribute("aria-label", title.textContent);
    select.style.cssText = "display:block;font:inherit;max-width:76vw;min-width:12em;padding:6px;margin:10px 0";
    select.required = !!required;
    cancel.textContent = "×";
    cancel.setAttribute("aria-label","Close");
    cancel.style.cssText = "display:block;margin-left:auto;font:inherit";
    title.append(select);
    dialog.append(title, cancel);
    const finish = index => {
        if (state.result !== -2) return;
        state.result = index;
        dialog.close();
    };
    select.onchange = () => finish(select.selectedIndex);
    select.onkeydown = e => { if (e.key === "Enter") finish(select.selectedIndex); };
    cancel.onclick = () => finish(-1);
    dialog.oncancel = () => finish(-1);
    dialog.onclick = e => { if (e.target === dialog) finish(-1); };
    return id;
});
EM_JS(void, component_picker_add, (const uint8_t *text, int size, int selected, int disabled), {
    const option = document.createElement("option");
    option.textContent = new TextDecoder().decode(HEAPU8.subarray(text,text+size));
    option.selected = !!selected;
    option.disabled = !!disabled;
    Module["scoopComponentPicker"].select.add(option);
});
EM_JS(void, component_picker_show, (), {
    const {dialog,select} = Module["scoopComponentPicker"];
    document.body.append(dialog);
    dialog.showModal();
    select.focus();
    // A deferred window event may have lost transient user activation.
    try { select.showPicker?.(); } catch (_) {}
});
EM_JS(int, component_picker_read, (int id), {
    const picker = Module["scoopComponentPicker"];
    return picker?.id === id ? picker.result : -1;
});
EM_JS(void, component_picker_close, (int id), {
    const picker = Module["scoopComponentPicker"];
    if (picker?.id === id) {
        picker.dialog.remove();
        Module["scoopComponentPicker"] = null;
    }
});

int scoop_component_select_begin(const uint8_t *label, int length, int required) {
    return component_picker_begin(label,length,required);
}
void scoop_component_select_add(const uint8_t *label, int length, int selected, int disabled) {
    component_picker_add(label,length,selected,disabled);
}
void scoop_component_select_show(void) { component_picker_show(); }
int scoop_component_select_read(int id) { return component_picker_read(id); }
void scoop_component_select_close(int id) { component_picker_close(id); }
