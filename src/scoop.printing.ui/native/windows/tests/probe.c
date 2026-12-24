// Compile with MSVC or clang-cl in a developer command prompt. Never contacts a printer.
#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <objbase.h>
#include <commdlg.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <wchar.h>

static HRESULT WINAPI fake_dialog(LPPRINTDLGEXW dialog);
static BOOL WINAPI fake_delete(HDC dc);
#define PrintDlgExW fake_dialog
#define DeleteDC fake_delete
#include "../dialog.c"
#undef DeleteDC
#undef PrintDlgExW

static int mode;
static int deletes;
static const WCHAR *port;

static BOOL WINAPI fake_delete(HDC dc) {
    assert(dc == (HDC)(uintptr_t)42);
    ++deletes;
    return TRUE;
}

static HRESULT WINAPI fake_dialog(LPPRINTDLGEXW dialog) {
    assert(dialog->nMinPage == 1 && dialog->nMaxPage == 6);
    assert(dialog->nMaxPageRanges >= 2 && dialog->lpPageRanges != NULL);
    assert(dialog->Flags & PD_USEDEVMODECOPIESANDCOLLATE);
    assert(dialog->Flags & PD_RETURNDC);
    assert(dialog->Flags & PD_HIDEPRINTTOFILE);
    dialog->hDC = (HDC)(uintptr_t)42;
    dialog->hDevMode = GlobalAlloc(GHND, sizeof(DEVMODEW));
    dialog->hDevNames = GlobalAlloc(GHND, 128 * sizeof(WCHAR));
    assert(dialog->hDevNames && dialog->hDevMode);
    DEVNAMES *names = GlobalLock(dialog->hDevNames);
    assert(names);
    names->wDeviceOffset = mode == 5 ? 1 : 8;
    names->wOutputOffset = 64;
    assert(wcscpy_s((WCHAR *)names + 8, 56, L"Office-\u6253\u5370") == 0);
    assert(wcscpy_s((WCHAR *)names + 64, 64, port) == 0);
    GlobalUnlock(dialog->hDevNames);
    dialog->dwResultAction = mode == 2 ? PD_RESULT_CANCEL :
                             mode == 3 ? PD_RESULT_APPLY : PD_RESULT_PRINT;
    if (mode == 4) dialog->Flags |= PD_PRINTTOFILE;
    if (mode != 7) {
        dialog->Flags |= PD_PAGENUMS;
        dialog->nPageRanges = 2;
        dialog->lpPageRanges[0].nFromPage = 2;
        dialog->lpPageRanges[0].nToPage = 2;
        dialog->lpPageRanges[1].nFromPage = 4;
        dialog->lpPageRanges[1].nToPage = mode == 6 ? 7 : 5;
    }
    return mode == 0 ? E_FAIL : S_OK;
}

static void verify(int scenario, const WCHAR *output, int expected, int transferred) {
    int prior = deletes;
    mode = scenario;
    port = output;
    Selection *selection = scoop_print_ui_choose((HWND)(uintptr_t)1, 6);
    if (!selection || scoop_print_ui_action(selection) != expected) {
        fprintf(stderr, "scenario=%d expected=%d actual=%d error=%ld\n", scenario,
                expected, selection ? selection->action : -1, selection ? selection->error : 0L);
        exit(1);
    }
    if (!scenario) assert(scoop_print_ui_error(selection) == (int32_t)E_FAIL);
    if (expected == 1) {
        assert(!strcmp(scoop_print_ui_queue(selection), "Office-\xe6\x89\x93\xe5\x8d\xb0"));
        assert(scoop_print_ui_count(selection) == (scenario == 7 ? 0 : 2));
        if (scenario != 7) {
            assert(scoop_print_ui_page(selection, 0, 0) == 2);
            assert(scoop_print_ui_page(selection, 1, 1) == 5);
        }
    }
    scoop_print_ui_release(selection, transferred);
    assert(deletes == prior + 1 - transferred);
}

int main(void) {
    verify(0, L"USB001", 0, 0);
    verify(1, L"USB001", 1, 1);
    verify(1, L"USB001", 1, 0);
    verify(2, L"USB001", 2, 0);
    verify(3, L"USB001", 3, 0);
    verify(4, L"USB001", 4, 0);
    verify(5, L"USB001", 4, 0);
    verify(6, L"USB001", 4, 0);
    verify(7, L"USB001", 1, 1);
    verify(1, L"PORTPROMPT:", 4, 0);
    verify(1, L"file:", 4, 0);
    verify(1, L"XPSPort:", 4, 0);
    verify(1, L"SHRFAX:", 4, 0);
    return 0;
}
