#define GDK_VERSION_MIN_REQUIRED GDK_VERSION_4_14
#define GDK_VERSION_MAX_ALLOWED GDK_VERSION_4_14
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-value"
#include <gtk/gtk.h>
#pragma clang diagnostic pop
#include <stdint.h>

// Read the exported image after present, independently of the drawing canvas.
uint64_t scoop_surface_test_gtk_pixel(GtkWidget *view) {
  for (GtkWidget *child = gtk_widget_get_first_child(view); child;
       child = gtk_widget_get_next_sibling(child)) {
    if (!GTK_IS_PICTURE(child))
      continue;
    GdkPaintable *paintable = gtk_picture_get_paintable(GTK_PICTURE(child));
    if (!GDK_IS_DMABUF_TEXTURE(paintable))
      return UINT64_MAX;
    GdkTextureDownloader *download =
        gdk_texture_downloader_new(GDK_TEXTURE(paintable));
    gdk_texture_downloader_set_format(download,
                                      GDK_MEMORY_R8G8B8A8_PREMULTIPLIED);
    gsize stride;
    GBytes *bytes = gdk_texture_downloader_download_bytes(download, &stride);
    gdk_texture_downloader_free(download);
    const uint8_t *p = g_bytes_get_data(bytes, NULL);
    uint64_t rgba = (uint64_t)p[0] << 24 | (uint64_t)p[1] << 16 |
                    (uint64_t)p[2] << 8 | p[3];
    g_bytes_unref(bytes);
    return rgba;
  }
  return UINT64_MAX;
}
