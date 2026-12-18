#include <emscripten.h>
#include <stdint.h>
#include <stdlib.h>

uint8_t *scoop_surface_web_pixels(int width, int height) {
    if (width <= 0 || height <= 0 || (size_t)width > SIZE_MAX / 4 / height)
        return NULL;
    return malloc((size_t)width * height * 4);
}

void scoop_surface_web_release(uint8_t *pixels) { free(pixels); }

EM_JS(int, present, (const uint8_t *pixels, int width, int height), {
  const canvas = Module["scoopWindow"].canvas;
  if (document.hidden || canvas.width !== width || canvas.height !== height) return 0;
  const rgba = new Uint8ClampedArray(HEAPU8.buffer, pixels, width * height * 4);
  canvas.getContext("2d").putImageData(new ImageData(rgba, width, height), 0, 0);
  return 1;
});

int scoop_surface_web_present(const uint8_t *pixels, int width, int height) {
    return present(pixels, width, height);
}
