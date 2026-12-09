#define COBJMACROS
#include "window.h"
#include <objidl.h>
#include <string.h>
#include <wincodec.h>

// Windows synthesizes CF_BITMAP for CF_DIB and CF_DIBV5 clipboard owners.
static HRESULT bitmap_png(HBITMAP bitmap, uint8_t **bytes, int64_t *length) {
  IWICImagingFactory *factory = NULL;
  IWICBitmap *source = NULL;
  IWICBitmapEncoder *encoder = NULL;
  IWICBitmapFrameEncode *frame = NULL;
  IStream *stream = NULL;
  UINT width = 0, height = 0;
  WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
  STATSTG stat = {0};
  HRESULT hr =
      CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                       &IID_IWICImagingFactory, (void **)&factory);
  if (SUCCEEDED(hr))
    hr = IWICImagingFactory_CreateBitmapFromHBITMAP(
        factory, bitmap, NULL, WICBitmapIgnoreAlpha, &source);
  if (SUCCEEDED(hr))
    hr = IWICBitmap_GetSize(source, &width, &height);
  if (SUCCEEDED(hr))
    hr = CreateStreamOnHGlobal(NULL, TRUE, &stream);
  if (SUCCEEDED(hr))
    hr = IWICImagingFactory_CreateEncoder(factory, &GUID_ContainerFormatPng,
                                          NULL, &encoder);
  if (SUCCEEDED(hr))
    hr = IWICBitmapEncoder_Initialize(encoder, stream, WICBitmapEncoderNoCache);
  if (SUCCEEDED(hr))
    hr = IWICBitmapEncoder_CreateNewFrame(encoder, &frame, NULL);
  if (SUCCEEDED(hr))
    hr = IWICBitmapFrameEncode_Initialize(frame, NULL);
  if (SUCCEEDED(hr))
    hr = IWICBitmapFrameEncode_SetSize(frame, width, height);
  if (SUCCEEDED(hr))
    hr = IWICBitmapFrameEncode_SetPixelFormat(frame, &format);
  if (SUCCEEDED(hr))
    hr = IWICBitmapFrameEncode_WriteSource(frame, (IWICBitmapSource *)source,
                                           NULL);
  if (SUCCEEDED(hr))
    hr = IWICBitmapFrameEncode_Commit(frame);
  if (SUCCEEDED(hr))
    hr = IWICBitmapEncoder_Commit(encoder);
  if (SUCCEEDED(hr))
    hr = IStream_Stat(stream, &stat, STATFLAG_NONAME);
  HGLOBAL memory = NULL;
  if (SUCCEEDED(hr))
    hr = GetHGlobalFromStream(stream, &memory);
  if (SUCCEEDED(hr)) {
    ULONGLONG n = stat.cbSize.QuadPart;
    const void *data = GlobalLock(memory);
    if (!data || n > SIZE_MAX || n > INT64_MAX || n > GlobalSize(memory)) {
      hr = E_FAIL;
    } else {
      *bytes = malloc((size_t)n);
      if (*bytes) {
        memcpy(*bytes, data, (size_t)n);
        *length = (int64_t)n;
      } else {
        hr = E_OUTOFMEMORY;
      }
    }
    if (data)
      GlobalUnlock(memory);
  }
  if (frame)
    IWICBitmapFrameEncode_Release(frame);
  if (encoder)
    IWICBitmapEncoder_Release(encoder);
  if (stream)
    IStream_Release(stream);
  if (source)
    IWICBitmap_Release(source);
  if (factory)
    IWICImagingFactory_Release(factory);
  return hr;
}

int64_t sw_clipboard_png(uint8_t **bytes, int64_t *length) {
  UINT png = RegisterClipboardFormatW(L"PNG");
  if (!png)
    return GetLastError();
  UINT mime = RegisterClipboardFormatW(L"image/png");
  if (!mime)
    return GetLastError();
  UINT format = IsClipboardFormatAvailable(png)    ? png
                : IsClipboardFormatAvailable(mime) ? mime
                                                   : CF_BITMAP;
  if (!IsClipboardFormatAvailable(format))
    return 0;
  if (!OpenClipboard(NULL))
    return GetLastError();
  HANDLE handle = GetClipboardData(format);
  int64_t error = 0;
  if (!handle) {
    error = ERROR_INVALID_DATA;
  } else if (format == CF_BITMAP) {
    error = bitmap_png((HBITMAP)handle, bytes, length);
  } else {
    SIZE_T size = GlobalSize(handle);
    const void *data = GlobalLock(handle);
    if (!data || size > INT64_MAX || !size) {
      error = ERROR_INVALID_DATA;
    } else if ((*bytes = malloc(size))) {
      memcpy(*bytes, data, size);
      *length = (int64_t)size;
    } else {
      error = ERROR_OUTOFMEMORY;
    }
    if (data)
      GlobalUnlock(handle);
  }
  CloseClipboard();
  return error;
}
