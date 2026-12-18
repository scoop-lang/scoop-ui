#include <emscripten.h>
#include <stdint.h>

EM_JS(int, font_name, (int index, uint8_t *out), {
    const names = Array.from(Module["scoopResources"].keys())
        .filter(name => /[.](ttf|ttc|otf|otc)$/i.test(name));
    if (index >= names.length) return 0;
    const bytes = new TextEncoder().encode(names[index]);
    if (out) HEAPU8.set(bytes, out >>> 0);
    return bytes.length;
});

int scoop_ui_web_font(int index, uint8_t *out) { return font_name(index, out); }
