#include "../shared/text.h"
#include "include/core/SkFontScanner.h"
#include "include/ports/SkFontMgr_android.h"
#include "include/ports/SkFontMgr_android_ndk.h"
#include "include/ports/SkFontScanner_FreeType.h"

sk_sp<SkFontMgr> st_system_fonts() {
  auto fonts = SkFontMgr_New_AndroidNDK(false, SkFontScanner_Make_FreeType());
  if (fonts && fonts->countFamilies() > 0)
    return fonts;
  // adb shell executables have no application font service.
  return SkFontMgr_New_Android(nullptr, SkFontScanner_Make_FreeType());
}

SkString st_system_family(int category) {
  static const char *families[] = {"sans-serif", "serif", "monospace"};
  if (category < 0 || category >= 3)
    throw std::invalid_argument("invalid system font category");
  return SkString(families[category]);
}
