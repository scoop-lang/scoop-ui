#include "../shared/text.h"
#include "include/ports/SkFontMgr_empty.h"

// The FreeType-backed empty manager decodes application-supplied bytes only.
sk_sp<SkFontMgr> st_system_fonts() { return SkFontMgr_New_Custom_Empty(); }

SkString st_system_family(int) {
  throw std::runtime_error("system fonts are unavailable in WebAssembly");
}
