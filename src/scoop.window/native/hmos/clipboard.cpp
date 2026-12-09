#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <database/pasteboard/oh_pasteboard.h>
#include <database/pasteboard/oh_pasteboard_err_code.h>
#include <database/udmf/udmf.h>
#include <database/udmf/uds.h>
#include <memory>
#include <string>

namespace {
template <typename T, void (*Destroy)(T *)>
using Owned = std::unique_ptr<T, decltype(Destroy)>;
using Data = Owned<OH_UdmfData, OH_UdmfData_Destroy>;
using PlainText = Owned<OH_UdsPlainText, OH_UdsPlainText_Destroy>;
using Board = Owned<OH_Pasteboard, OH_Pasteboard_Destroy>;
struct Writer {
  Data data{OH_UdmfData_Create(), OH_UdmfData_Destroy};
};
int64_t status(int code) {
  if (code == ERR_DEVICE_NOT_SUPPORTED)
    return -1;
  if (code == ERR_BUSY)
    return -5;
  return code;
}
bool plain(const uint8_t *type, int64_t length) {
  return length == 10 && type && !memcmp(type, "text/plain", 10);
}
} // namespace

extern "C" {
struct SWHClipboardText {
  uint8_t *bytes;
  int64_t length, error;
};
struct SWHClipboardCreated {
  void *pointer;
  int64_t error;
};
SWHClipboardCreated scoop_window_clipboard_create() {
  try {
    auto value = std::make_unique<Writer>();
    return value->data ? SWHClipboardCreated{value.release(), 0}
                       : SWHClipboardCreated{nullptr, ENOMEM};
  } catch (const std::bad_alloc &) {
    return {nullptr, ENOMEM};
  }
}
int64_t scoop_window_clipboard_add(void *pointer, const uint8_t *type,
                                   int64_t typeLength, const uint8_t *bytes,
                                   int64_t length) {
  if (!plain(type, typeLength))
    return -1;
  if (!pointer || length < 0 || (!bytes && length))
    return EINVAL;
  try {
    auto *writer = static_cast<Writer *>(pointer);
    const std::string value(reinterpret_cast<const char *>(bytes), length);
    if (value.find('\0') != std::string::npos)
      return EINVAL;
    PlainText text(OH_UdsPlainText_Create(), OH_UdsPlainText_Destroy);
    Owned<OH_UdmfRecord, OH_UdmfRecord_Destroy> record(OH_UdmfRecord_Create(),
                                                       OH_UdmfRecord_Destroy);
    if (!text || !record)
      return ENOMEM;
    int code = OH_UdsPlainText_SetContent(text.get(), value.c_str());
    if (!code)
      code = OH_UdmfRecord_AddPlainText(record.get(), text.get());
    if (!code)
      code = OH_UdmfData_AddRecord(writer->data.get(), record.get());
    return status(code);
  } catch (const std::bad_alloc &) {
    return ENOMEM;
  }
}
int64_t scoop_window_clipboard_write(void *pointer, void *) {
  Board board(OH_Pasteboard_Create(), OH_Pasteboard_Destroy);
  if (!board)
    return ENOMEM;
  return status(OH_Pasteboard_SetData(
      board.get(), static_cast<Writer *>(pointer)->data.get()));
}
void scoop_window_clipboard_destroy(void *pointer) {
  delete static_cast<Writer *>(pointer);
}
SWHClipboardText scoop_window_clipboard_read(const uint8_t *type,
                                             int64_t length) {
  if (!plain(type, length))
    return {nullptr, 0, -1};
  Board board(OH_Pasteboard_Create(), OH_Pasteboard_Destroy);
  if (!board)
    return {nullptr, 0, ENOMEM};
  if (!OH_Pasteboard_HasData(board.get()))
    return {};
  int code = 0;
  Data data(OH_Pasteboard_GetData(board.get(), &code), OH_UdmfData_Destroy);
  if (code || !data)
    return {nullptr, 0, code ? status(code) : EIO};
  PlainText text(OH_UdsPlainText_Create(), OH_UdsPlainText_Destroy);
  if (!text)
    return {nullptr, 0, ENOMEM};
  if (!OH_UdmfData_HasType(data.get(), OH_UdsPlainText_GetType(text.get())))
    return {};
  code = OH_UdmfData_GetPrimaryPlainText(data.get(), text.get());
  if (code)
    return {nullptr, 0, status(code)};
  const char *value = OH_UdsPlainText_GetContent(text.get());
  if (!value)
    return {nullptr, 0, EIO};
  const auto size = strlen(value);
  auto *result = static_cast<uint8_t *>(malloc(size ? size : 1));
  if (!result)
    return {nullptr, 0, ENOMEM};
  memcpy(result, value, size);
  return {result, static_cast<int64_t>(size), 0};
}
void scoop_window_clipboard_release(uint8_t *pointer) { free(pointer); }

// HarmonyOS has no independent PRIMARY selection buffer.
struct SWHPrimaryClaim {
  int64_t generation, error;
};
int32_t scoop_window_primary_flags(void *) { return 0; }
SWHClipboardText scoop_window_primary_read(void *) { return {}; }
SWHPrimaryClaim scoop_window_primary_claim(void *, const uint8_t *, int64_t) {
  return {};
}
int32_t scoop_window_primary_current(void *, int64_t) { return 0; }
int64_t scoop_window_primary_release(void *, int64_t) { return 0; }
}
