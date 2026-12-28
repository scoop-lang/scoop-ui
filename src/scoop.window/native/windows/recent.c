#define COBJMACROS
#include "window.h"
#include <shlobj.h>
#include <shobjidl.h>
#include <propsys.h>
#include <initguid.h>
#include <propkey.h>

// Use a link back to this executable. Recording a bare path would let the
// system's default file handler receive the selection instead.
int32_t scoop_window_add_recent_link(const uint8_t *args, int64_t args_len,
                                     const uint8_t *title, int64_t title_len,
                                     const uint8_t *description, int64_t desc_len) {
  IShellLinkW *link = NULL;
  IPropertyStore *store = NULL;
  PWSTR id = NULL;
  WCHAR *exe = calloc(32768, sizeof(WCHAR));
  WCHAR *params = sw_wide(args, args_len);
  WCHAR *name = sw_wide(title, title_len);
  WCHAR *tip = sw_wide(description, desc_len);
  int32_t submitted = 0;
  if (!exe || !params || !name || !tip)
    goto done;
  DWORD length = GetModuleFileNameW(NULL, exe, 32768);
  if (!length || length >= 32768)
    goto done;
  if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER,
                              &IID_IShellLinkW, (void **)&link)) ||
      FAILED(IShellLinkW_SetPath(link, exe)) ||
      FAILED(IShellLinkW_SetArguments(link, params)) ||
      FAILED(IShellLinkW_SetIconLocation(link, exe, 0)) ||
      FAILED(IShellLinkW_SetDescription(link, tip)) ||
      FAILED(IShellLinkW_QueryInterface(link, &IID_IPropertyStore,
                                       (void **)&store)))
    goto done;

  PROPVARIANT value = {0};
  value.vt = VT_LPWSTR;
  value.pwszVal = name;
  if (FAILED(IPropertyStore_SetValue(store, &PKEY_Title, &value)) ||
      FAILED(IPropertyStore_Commit(store)))
    goto done;
  if (SUCCEEDED(GetCurrentProcessExplicitAppUserModelID(&id)) && id) {
    SHARDAPPIDINFOLINK item = {link, id};
    SHAddToRecentDocs(SHARD_APPIDINFOLINK, &item);
  } else {
    SHAddToRecentDocs(SHARD_LINK, link);
  }
  submitted = 1;
done:
  if (store)
    IPropertyStore_Release(store);
  if (link)
    IShellLinkW_Release(link);
  CoTaskMemFree(id);
  free(exe);
  free(params);
  free(name);
  free(tip);
  return submitted;
}
