#include <emscripten.h>
#include <stdint.h>
#include <stdlib.h>

EM_JS(void, web_menu, (double x, double y), {
    const w = Module["scoopWindow"];
    const menu = w.menu = document.createElement("div");
    w.placeMenu = () => {
        const r = w.rect(), view = window.visualViewport;
        const left = view?.offsetLeft || 0, top = view?.offsetTop || 0;
        const right = left + (view?.width || innerWidth), bottom = top + (view?.height || innerHeight);
        menu.style.left = Math.max(left,Math.min(right-menu.offsetWidth,x+r.left))+"px";
        menu.style.top = Math.max(top,Math.min(bottom-menu.offsetHeight,y+r.top))+"px";
    };
    Object.assign(menu.style, {position:"fixed", zIndex:"2147483647",
        padding:"4px", background:"Canvas", border:"1px solid ButtonBorder"});
    menu.setAttribute("role","menu");
    menu.onpointerdown = e => e.preventDefault();
    document.body.append(menu);
});

void scoop_window_web_menu(double x, double y) { web_menu(x,y); }

EM_JS(void, menu_item, (int code, const uint8_t *label, int size), {
    const w = Module["scoopWindow"];
    const button = document.createElement("button");
    button.setAttribute("role","menuitem");
    button.style.cssText="display:block;width:100%;padding:4px 20px;text-align:left";
    button.textContent = new TextDecoder().decode(HEAPU8.subarray(label,label+size));
    button.mask = 1 << (code-4);
    button.onclick = () => w.command(code,true);
    w.menu.append(button);
    w.placeMenu();
});

void scoop_window_web_menu_item(int role, const uint8_t *label, int length) {
    menu_item(role,label,length);
}

EM_JS(void, menu_update, (int flags), {
    for (const button of Module["scoopWindow"].menu.children)
        button.disabled = !(flags & button.mask);
});
void scoop_window_web_menu_update(int flags) { menu_update(flags); }

EM_JS(void, menu_close, (), {
    const w = Module["scoopWindow"];
    w.menu?.remove();
    w.menu = w.placeMenu = null;
});
void scoop_window_web_menu_close(void) { menu_close(); }

EM_JS(int, drag_preview, (int width, int height, const uint8_t *pixels,
                          double css_width, double css_height, double hot_x, double hot_y), {
    const w = Module["scoopWindow"];
    const preview = w.preview = document.createElement("canvas");
    preview.width = width;
    preview.height = height;
    preview.hotX = hot_x;
    preview.hotY = hot_y;
    Object.assign(preview.style, {position:"fixed",pointerEvents:"none",
        width:css_width+"px",height:css_height+"px",opacity:"0.7",visibility:"hidden"});
    const data = new Uint8ClampedArray(HEAPU8.buffer, pixels, width*height*4);
    preview.getContext("2d").putImageData(new ImageData(data,width,height),0,0);
    document.body.append(preview);
    return 0;
});

int64_t scoop_window_drag_preview(void *owner, int width, int height,
                                  const uint8_t *pixels, double css_width,
                                  double css_height, double hot_x, double hot_y) {
    return drag_preview(width,height,pixels,css_width,css_height,hot_x,hot_y);
}

EM_JS(void, drag_position, (double x, double y), {
    const w = Module["scoopWindow"];
    if (!w.dragging) w.beginDrag();
    if (!w.preview) return;
    const r=w.rect();
    Object.assign(w.preview.style, {left:(r.left+x-w.preview.hotX)+"px",
        top:(r.top+y-w.preview.hotY)+"px",visibility:"visible"});
});
void scoop_window_web_drag_position(void *owner,double x,double y) { drag_position(x,y); }

EM_JS(void, drag_end, (), {
    const w = Module["scoopWindow"];
    w.preview?.remove();
    w.preview = null;
    w.dragging = false;
    w.updateCursor();
});
void scoop_window_web_drag_end(void *owner) { drag_end(); }

EM_JS(int, haptic, (int pattern), {
    if (!navigator.vibrate) return -1;
    return navigator.vibrate([10,5,15][pattern]) ? 0 : 1;
});
int64_t scoop_window_haptic_feedback(void *owner, int kind) { return haptic(kind); }
