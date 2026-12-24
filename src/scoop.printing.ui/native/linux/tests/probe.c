// White-box GTK lifecycle test. Run only with run.py in a fresh Xvfb and an empty working directory.
#include "../panel.c"
#include <gtk/gtkunixprint.h>

static int result, strips;
static const char *scenario;

static int32_t event(void *ctx, int32_t page_number, void *handle) {
    (void)ctx;
    if (page_number < 0) {
        g_assert_cmpint(result, ==, 0);
        result = page_number;
        return 1;
    }
    g_assert_cmpint(page_number, ==, 1);
    Panel *panel = handle;
    Page page = scoop_print_gtk_page(panel);
    Strip strip = {32, 256, 128 * (strips % 2), 128, 0, 0, page.width, page.height};
    guint32 pixels[32 * 132];
    for (size_t i = 0; i < G_N_ELEMENTS(pixels); ++i)
        pixels[i] = i < 64 || i >= 32 * 130 ? 0xff00ff00 : (strips % 2 ? 0xff0000ff : 0xffff0000);
    g_assert_cmpint(scoop_print_gtk_strip(panel, strip, (uint8_t *)pixels, 0, 2), ==, 0);
    g_assert_cmpint(scoop_print_gtk_strip(panel, strip, (uint8_t *)pixels, sizeof pixels, 2), ==, 1);
    ++strips;
    if (!strcmp(scenario, "fail")) return 0;
    if (!strcmp(scenario, "stop")) scoop_print_gtk_cancel(panel);
    return strips % 2 ? 1 : 2;
}

int main(int argc, char **argv) {
    g_assert_cmpint(argc, ==, 2);
    g_assert_cmpstr(g_getenv("CUPS_SERVER"), ==, "127.0.0.1:9");
    scenario = argv[1];
    g_set_application_name("Scoop Print Probe");
    gtk_init();
    g_object_set(gtk_settings_get_default(), "gtk-print-backends", "file", NULL);
    GtkWindow *parent = GTK_WINDOW(gtk_window_new());
    gtk_window_present(parent);
    Panel *panel = scoop_print_gtk_begin(parent, 4, "Scoop fixture", 0, event, NULL);
    g_assert_nonnull(panel);
    if (g_str_has_prefix(scenario, "portal")) {
        g_assert_null(panel->dialog);
        if (!strcmp(scenario, "portal-wait") || !strcmp(scenario, "portal-late")) {
            while (!g_file_test("waiting", G_FILE_TEST_EXISTS)) {
                g_main_context_iteration(NULL, FALSE);
                g_usleep(1000);
            }
            scoop_print_gtk_cancel(panel);
        }
        while (!result) g_main_context_iteration(NULL, TRUE);
        scoop_print_gtk_release(panel);
        if (!strcmp(scenario, "portal")) {
            // GTK 4.18 forwards the PDF but reports neither acceptance nor refusal.
            if (gtk_get_minor_version() == 18) g_assert_cmpint(result, ==, UNKNOWN);
            else if (gtk_get_minor_version() >= 22) g_assert_cmpint(result, ==, COMPLETED);
            else g_assert_true(result == COMPLETED || result == UNKNOWN);
            g_assert_cmpint(strips, ==, 4);
            g_assert_true(g_file_test("captured.pdf", G_FILE_TEST_EXISTS));
        } else if (!strcmp(scenario, "portal-fail")) {
            g_assert_cmpint(result, ==, UNKNOWN);
            g_assert_cmpint(strips, ==, 4);
        } else {
            g_assert_cmpint(result, ==, CANCELLED);
            g_assert_cmpint(strips, ==, 0);
        }
        gtk_window_destroy(parent);
        if (!strcmp(scenario, "portal-late")) {
            // Force a successful PreparePrint response after both owner and session are gone.
            g_assert_true(g_file_set_contents("retired", "", 0, NULL));
            gint64 until = g_get_monotonic_time() + G_TIME_SPAN_SECOND;
            while (g_get_monotonic_time() < until) {
                g_main_context_iteration(NULL, FALSE);
                g_usleep(1000);
            }
            g_assert_cmpint(strips, ==, 0);
        }
        while (g_main_context_iteration(NULL, FALSE)) {}
        return 0;
    }
    if (!strcmp(scenario, "no-portal")) {
        g_assert_null(panel->dialog);
        while (!result) g_main_context_iteration(NULL, TRUE);
        scoop_print_gtk_release(panel);
        gtk_window_destroy(parent);
        while (g_main_context_iteration(NULL, FALSE)) {}
        g_assert_cmpint(result, ==, UNAVAILABLE);
        g_assert_cmpint(strips, ==, 0);
        return 0;
    }
    g_assert_nonnull(panel->dialog);
    GtkPrintUnixDialog *dialog = GTK_PRINT_UNIX_DIALOG(panel->dialog);
    GtkPrintSettings *settings = gtk_print_settings_new();
    gtk_print_settings_set_printer(settings, "Print to File");
    gtk_print_unix_dialog_set_settings(dialog, settings);
    g_object_unref(settings);
    while (!gtk_print_unix_dialog_get_selected_printer(dialog))
        g_main_context_iteration(NULL, TRUE);
    GtkPrinter *printer = gtk_print_unix_dialog_get_selected_printer(dialog);
    g_assert_true(gtk_printer_is_virtual(printer));
    g_assert_cmpstr(gtk_printer_get_name(printer), ==, "Print to File");
    if (!strcmp(scenario, "dismiss")) {
        scoop_print_gtk_cancel(panel);
    } else {
        GtkPageRange range = {1, 1};
        settings = gtk_print_unix_dialog_get_settings(dialog);
        gtk_print_settings_set(settings, GTK_PRINT_SETTINGS_OUTPUT_FILE_FORMAT, "pdf");
        gtk_print_settings_set_print_pages(settings, GTK_PRINT_PAGES_RANGES);
        gtk_print_settings_set_page_ranges(settings, &range, 1);
        gtk_print_settings_set_n_copies(settings, 2);
        gtk_print_unix_dialog_set_settings(dialog, settings);
        g_object_unref(settings);
        printer = gtk_print_unix_dialog_get_selected_printer(dialog);
        g_assert_true(printer && gtk_printer_is_virtual(printer));
        g_assert_cmpstr(gtk_printer_get_name(printer), ==, "Print to File");
        int response = !strcmp(scenario, "deny") ? GTK_RESPONSE_APPLY : GTK_RESPONSE_OK;
        g_signal_emit_by_name(dialog, "response", response);
    }
    while (!result) g_main_context_iteration(NULL, TRUE);
    scoop_print_gtk_release(panel);
    gtk_window_destroy(parent);
    while (g_main_context_iteration(NULL, FALSE)) {}
    if (!strcmp(scenario, "print")) {
        g_assert_cmpint(result, ==, COMPLETED);
        g_assert_cmpint(strips, ==, 4);
    } else if (!strcmp(scenario, "deny")) {
        g_assert_cmpint(result, ==, DENIED);
        g_assert_cmpint(strips, ==, 0);
    } else if (!strcmp(scenario, "fail")) {
        g_assert_cmpint(result, ==, FAILED);
        g_assert_cmpint(strips, ==, 1);
    } else {
        g_assert_cmpint(result, ==, CANCELLED);
        g_assert_cmpint(strips, ==, !strcmp(scenario, "stop") ? 1 : 0);
    }
    return 0;
}
