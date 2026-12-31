#include <emscripten.h>
#include <stdint.h>

// File objects stay in the browser. A host can retain them by id from the canvas event.
EM_JS(int, ui_zone_create, (), {
    const w = Module["scoopWindow"];
    if (!w) return 0;
    const zones = Module["scoopComponentZones"] ||= new Map();
    const id = (Module["scoopZoneId"] || 0) + 1;
    Module["scoopZoneId"] = id;
    const z = {queue: [], hovered: false, visible: false, canvas: w.canvas};
    zones.set(id, z);
    z.add = files => {
        const detail = [];
        for (const file of files) {
            const key = file.name + "/" + file.size + "/" + file.lastModified;
            z.queue.push({name: file.name, type: file.type, key, size: file.size});
            detail.push({id: key, file});
        }
        z.canvas.dispatchEvent(new CustomEvent("scoopfiles", {detail}));
    };
    z.drag = event => {
        if (!event.dataTransfer?.types.includes("Files")) return;
        const box = w.rect();
        const x = event.clientX - box.left, y = event.clientY - box.top;
        z.hovered = z.visible && x >= z.x && x < z.right && y >= z.y && y < z.bottom;
        if (!z.hovered) return;
        event.preventDefault();
        if (event.type === "drop") {
            z.hovered = false;
            z.add(event.dataTransfer.files);
        } else event.dataTransfer.dropEffect = "copy";
    };
    z.leave = () => { z.hovered = false; };
    z.canvas.addEventListener("dragover", z.drag);
    z.canvas.addEventListener("dragleave", z.leave);
    z.canvas.addEventListener("drop", z.drag);
    return id;
});
EM_JS(int, ui_zone_bounds, (int id, double x, double y, double width, double height), {
    const z = Module["scoopComponentZones"]?.get(id);
    if (!z) return 0;
    z.visible = width > 0 && height > 0;
    z.x = x; z.y = y; z.right = x + width; z.bottom = y + height;
    return z.visible && z.hovered ? 1 : 0;
});
EM_JS(void, ui_zone_choose, (int id, int multiple), {
    const z = Module["scoopComponentZones"]?.get(id);
    if (!z) return;
    const picker = document.createElement("input");
    picker.type = "file";
    picker.multiple = !!multiple;
    picker.onchange = () => { if (Module["scoopComponentZones"].has(id)) z.add(picker.files); };
    picker.click();
});
EM_JS(double, ui_zone_size, (int id), {
    return Module["scoopComponentZones"]?.get(id)?.queue[0]?.size ?? -1;
});
EM_JS(int, ui_zone_string, (int id, int field, uint8_t *dst), {
    const file = Module["scoopComponentZones"].get(id).queue[0];
    const text = field === 0 ? file.name : field === 1 ? file.type : file.key;
    const bytes = new TextEncoder().encode(text);
    if (dst) HEAPU8.set(bytes, dst);
    return bytes.length;
});
EM_JS(void, ui_zone_next, (int id), {
    Module["scoopComponentZones"].get(id).queue.shift();
});
EM_JS(void, ui_zone_close, (int id), {
    const zones = Module["scoopComponentZones"];
    const z = zones?.get(id);
    if (!z) return;
    z.canvas.removeEventListener("dragover", z.drag);
    z.canvas.removeEventListener("dragleave", z.leave);
    z.canvas.removeEventListener("drop", z.drag);
    zones.delete(id);
});
int scoop_component_zone(void) { return ui_zone_create(); }
int scoop_component_zone_bounds(int id, double x, double y, double w, double h) { return ui_zone_bounds(id,x,y,w,h); }
void scoop_component_zone_choose(int id, int multiple) { ui_zone_choose(id,multiple); }
double scoop_component_zone_size(int id) { return ui_zone_size(id); }
int scoop_component_zone_string(int id, int field, uint8_t *dst) { return ui_zone_string(id,field,dst); }
void scoop_component_zone_next(int id) { ui_zone_next(id); }
void scoop_component_zone_close(int id) { ui_zone_close(id); }
