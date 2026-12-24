#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <objbase.h>
#include <commdlg.h>
#include <stdint.h>
#include <wchar.h>
#include <stdlib.h>

// PrintDlgEx only selects a device. The core service owns StartDoc and all subsequent GDI calls.
typedef struct {
    HDC dc;
    char *queue;
    PRINTPAGERANGE *ranges;
    DWORD count;
    int32_t action;
    HRESULT error;
} Selection;

static char *copy_name(HGLOBAL names) {
    if (!names || GlobalSize(names) < sizeof(DEVNAMES)) return NULL;
    size_t length = GlobalSize(names) / sizeof(WCHAR);
    const DEVNAMES *info = GlobalLock(names);
    if (!info) return NULL;
    const WCHAR *strings = (const WCHAR *)info;
    char *result = NULL;
    if (info->wDeviceOffset >= sizeof(DEVNAMES) / sizeof(WCHAR) &&
        info->wOutputOffset >= sizeof(DEVNAMES) / sizeof(WCHAR) &&
        info->wDeviceOffset < length && info->wOutputOffset < length) {
        const WCHAR *name = strings + info->wDeviceOffset;
        const WCHAR *output = strings + info->wOutputOffset;
        if (*name && wmemchr(name, 0, length - info->wDeviceOffset) &&
            wmemchr(output, 0, length - info->wOutputOffset) &&
            _wcsicmp(output, L"FILE:") != 0 && _wcsicmp(output, L"FILE") != 0 &&
            _wcsicmp(output, L"XPSPort:") != 0 && _wcsicmp(output, L"SHRFAX:") != 0 &&
            _wcsicmp(output, L"PORTPROMPT:") != 0) {
            int count = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, name, -1,
                                             NULL, 0, NULL, NULL);
            if (count > 0) {
                result = malloc((size_t)count);
                if (result && !WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, name, -1,
                                                   result, count, NULL, NULL)) {
                    free(result);
                    result = NULL;
                }
            }
        }
    }
    GlobalUnlock(names);
    return result;
}

Selection *scoop_print_ui_choose(HWND parent, int32_t pages) {
    if (!parent || pages < 1) return NULL;
    Selection *result = calloc(1, sizeof(*result));
    if (!result) return NULL;
    result->error = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (FAILED(result->error)) return result;
    PRINTDLGEXW dialog = {0};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = parent;
    dialog.Flags = PD_RETURNDC | PD_USEDEVMODECOPIESANDCOLLATE | PD_NOSELECTION |
                   PD_NOCURRENTPAGE | PD_DISABLEPRINTTOFILE | PD_HIDEPRINTTOFILE;
    dialog.nStartPage = START_PAGE_GENERAL;
    dialog.nMinPage = 1;
    dialog.nMaxPage = (DWORD)pages;
    dialog.nCopies = 1;
    dialog.nMaxPageRanges = (DWORD)pages;
    result->ranges = calloc((size_t)pages, sizeof(PRINTPAGERANGE));
    dialog.lpPageRanges = result->ranges;
    result->error = result->ranges ? PrintDlgExW(&dialog) : E_OUTOFMEMORY;
    result->dc = dialog.hDC;
    if (result->error == S_OK) {
        if (dialog.dwResultAction == PD_RESULT_CANCEL) result->action = 2;
        else if (dialog.dwResultAction == PD_RESULT_APPLY) result->action = 3;
        else if (dialog.dwResultAction == PD_RESULT_PRINT &&
                 (!dialog.hDC || (dialog.Flags & (PD_PRINTTOFILE | PD_SELECTION | PD_CURRENTPAGE)))) {
            result->action = 4;
        } else if (dialog.dwResultAction == PD_RESULT_PRINT) {
            BOOL ranged = (dialog.Flags & PD_PAGENUMS) != 0;
            BOOL valid = !ranged || (dialog.nPageRanges > 0 && dialog.nPageRanges <= (DWORD)pages);
            result->count = ranged && valid ? dialog.nPageRanges : 0;
            for (DWORD i = 0; i < result->count; ++i) {
                PRINTPAGERANGE r = result->ranges[i];
                if (r.nFromPage < 1 || r.nToPage < r.nFromPage || r.nToPage > (DWORD)pages)
                    valid = FALSE;
            }
            if (valid) result->queue = copy_name(dialog.hDevNames);
            result->action = result->queue ? 1 : 4;
        }
    }
    if (dialog.hDevMode) GlobalFree(dialog.hDevMode);
    if (dialog.hDevNames) GlobalFree(dialog.hDevNames);
    CoUninitialize();
    return result;
}

int32_t scoop_print_ui_action(Selection *s) { return s->action; }
int32_t scoop_print_ui_error(Selection *s) { return (int32_t)s->error; }
int32_t scoop_print_ui_count(Selection *s) { return (int32_t)s->count; }
int32_t scoop_print_ui_page(Selection *s, int32_t i, int32_t end) {
    if (i < 0 || (DWORD)i >= s->count) return 0;
    return (int32_t)(end ? s->ranges[i].nToPage : s->ranges[i].nFromPage);
}
const char *scoop_print_ui_queue(Selection *s) { return s->queue; }
HDC scoop_print_ui_dc(Selection *s) { return s->dc; }
void scoop_print_ui_release(Selection *s, int32_t transferred) {
    if (s->dc && !transferred) DeleteDC(s->dc);
    free(s->queue);
    free(s->ranges);
    free(s);
}
