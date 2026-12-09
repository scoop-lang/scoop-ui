#ifndef SCOOP_WINDOW_HMOS_UNICODE_H
#define SCOOP_WINDOW_HMOS_UNICODE_H
#include <unicode/ubrk.h>
#include <unicode/ustring.h>

// Resolve the public system ICU API in its own module: Skia also embeds ICU,
// with a different version and unversioned entry points.
struct SWHUnicode {
  decltype(&u_strFromUTF8) fromUtf8;
  decltype(&u_strToUTF8) toUtf8;
  decltype(&u_strCaseCompare) compare;
  decltype(&ubrk_open) openBreaks;
  decltype(&ubrk_close) closeBreaks;
  decltype(&ubrk_isBoundary) isBoundary;
  decltype(&ubrk_preceding) preceding;
  decltype(&ubrk_following) following;
};
const SWHUnicode &swh_unicode();
#endif
