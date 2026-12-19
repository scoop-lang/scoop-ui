#include <emscripten.h>
#include <stdint.h>
#include <stdlib.h>

EM_JS(int, renderer, (), {
  const request = Module["scoopWindow"].renderer;
  if (request === "webgpu") return 3;
  return request === "webgl2" ? 1 : request === "auto" ? 2 : 0;
});

EM_JS(int, bind_renderer, (int backend), {
  const w = Module["scoopWindow"];
  if (backend === 3) {
    if (!w.gpuContext || w.gpuError) return 0;
    w.activeRenderer = "webgpu";
    return 1;
  }
  if (!backend) {
    try { w.ctx2d = w.canvas.getContext("2d"); } catch (_) { return 0; }
    if (!w.ctx2d) return 0;
  }
  w.activeRenderer = backend ? "webgl2" : "raster";
  return 1;
});

EM_JS(int, is_current, (int width, int height), {
  const w = Module["scoopWindow"];
  return !w.closed && !w.glLost && !w.gpuError && !document.hidden &&
    w.canvas.width === width && w.canvas.height === height;
});

int scoop_surface_web_renderer(void) { return renderer(); }
int scoop_surface_web_bind(int backend) { return bind_renderer(backend); }
int scoop_surface_web_current(int width, int height) { return is_current(width, height); }

uint8_t *scoop_surface_web_pixels(int width, int height) {
    if (width <= 0 || height <= 0 || (size_t)width > SIZE_MAX / 4 / height)
        return NULL;
    return malloc((size_t)width * height * 4);
}

void scoop_surface_web_release(uint8_t *pixels) { free(pixels); }

EM_JS(int, present, (const uint8_t *pixels, int width, int height), {
  const w = Module["scoopWindow"];
  const rgba = new Uint8ClampedArray(HEAPU8.buffer, pixels, width * height * 4);
  w.ctx2d.putImageData(new ImageData(rgba, width, height), 0, 0);
  return 1;
});

int scoop_surface_web_present(const uint8_t *pixels, int width, int height) {
    return present(pixels, width, height);
}
