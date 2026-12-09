#include "unicode.h"
#include <dlfcn.h>
#include <stdexcept>

const SWHUnicode &swh_unicode() {
  static const SWHUnicode value = [] {
    void *library = dlopen("libicu.so", RTLD_NOW | RTLD_LOCAL);
    if (!library)
      throw std::runtime_error("load system ICU");
    SWHUnicode result{
        reinterpret_cast<decltype(&u_strFromUTF8)>(
            dlsym(library, "u_strFromUTF8")),
        reinterpret_cast<decltype(&u_strToUTF8)>(dlsym(library, "u_strToUTF8")),
        reinterpret_cast<decltype(&u_strCaseCompare)>(
            dlsym(library, "u_strCaseCompare")),
        reinterpret_cast<decltype(&ubrk_open)>(dlsym(library, "ubrk_open")),
        reinterpret_cast<decltype(&ubrk_close)>(dlsym(library, "ubrk_close")),
        reinterpret_cast<decltype(&ubrk_isBoundary)>(
            dlsym(library, "ubrk_isBoundary")),
        reinterpret_cast<decltype(&ubrk_preceding)>(
            dlsym(library, "ubrk_preceding")),
        reinterpret_cast<decltype(&ubrk_following)>(
            dlsym(library, "ubrk_following"))};
    if (!result.fromUtf8 || !result.toUtf8 || !result.compare ||
        !result.openBreaks || !result.closeBreaks || !result.isBoundary ||
        !result.preceding || !result.following) {
      dlclose(library);
      throw std::runtime_error("missing system ICU text API");
    }
    // The native-app and its text callbacks remain loaded until process exit.
    return result;
  }();
  return value;
}
