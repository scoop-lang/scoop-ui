#include "text.h"

#if !defined(__APPLE__)
std::vector<sk_sp<SkTypeface>> st_data_faces(const sk_sp<SkFontMgr> &system,
                                             const sk_sp<SkData> &data,
                                             int first, int count) {
  std::vector<sk_sp<SkTypeface>> result;
  for (int index = 0; index < count; ++index) {
    auto face = system->makeFromData(data, first + index);
    if (!face)
      return {};
    result.push_back(std::move(face));
  }
  return result;
}
#endif

STFonts::STFonts(sk_sp<SkFontMgr> manager, bool enabled)
    : system(std::move(manager)), fallback(enabled) {
  if (!fallback)
    return;
  static const char *aliases[] = {"sans-serif", "serif", "monospace"};
  for (int category = 0; category < 3; ++category) {
    auto family = st_system_family(category);
    auto styles = system->matchFamily(family.c_str());
    if (styles->count() == 0)
      throw std::runtime_error("system generic font is unavailable");
    // A manager that resolves the generic name keeps its own style matching rules.
    if (family.equals(aliases[category]))
      continue;
    for (int index = 0; index < styles->count(); ++index) {
      auto face = styles->createTypeface(index);
      if (!face)
        throw std::runtime_error("system generic font style is unavailable");
      system_aliases.push_back({std::move(face), SkString(aliases[category])});
    }
  }
}

// Private provider keys cannot collide with a UTF-8 family name from Scoop.
static SkString face_key(const SkTypeface &face) {
  SkString key("\xff");
  key.appendU32(face.uniqueID());
  return key;
}

STParagraphBuilder::STParagraphBuilder(const STFonts &source)
    : fonts(sk_make_sp<sgt::FontCollection>()) {
  auto assets = sk_make_sp<sgt::TypefaceFontProvider>();
  for (const auto &entry : source.entries)
    assets->registerTypeface(entry.face, entry.family);

  // SkParagraph selects just one face per family. Make the other explicit
  // faces individually addressable without touching the system style sets.
  const int families = assets->countFamilies();
  for (int i = 0; i < families; ++i) {
    auto styles = assets->createStyleSet(i);
    if (styles->count() < 2)
      continue;
    SkString name;
    assets->getFamilyName(i, &name);
    multi_face_families.emplace(name.c_str(), styles);
    for (int j = 0; j < styles->count(); ++j) {
      auto face = styles->createTypeface(j);
      assets->registerTypeface(face, face_key(*face));
    }
  }
  for (const auto &entry : source.system_aliases) {
    const bool explicit_family = std::any_of(
        source.entries.begin(), source.entries.end(),
        [&](const STFontEntry &value) { return value.family == entry.family; });
    if (!explicit_family)
      assets->registerTypeface(entry.face, entry.family);
  }
  fonts->setAssetFontManager(assets);
  if (source.fallback)
    fonts->setDefaultFontManager(source.system);
  else
    fonts->disableFontFallback();
}

sgt::TextStyle STParagraphBuilder::resolve(sgt::TextStyle value) const {
  if (multi_face_families.empty())
    return value;
  std::vector<SkString> families;
  for (const auto &name : value.getFontFamilies()) {
    // Keep the normal weight/width/slant match first. Try the remaining
    // faces in registration order before moving on to the next family.
    families.push_back(name);
    auto found = multi_face_families.find(name.c_str());
    if (found == multi_face_families.end())
      continue;
    const auto &styles = found->second;
    auto primary = styles->matchStyle(value.getFontStyle());
    for (int i = 0; i < styles->count(); ++i) {
      auto face = styles->createTypeface(i);
      if (face != primary)
        families.push_back(face_key(*face));
    }
  }
  value.setFontFamilies(std::move(families));
  return value;
}

extern "C" {
void *scoop_graphics_text_fonts_create(bool fallback) {
  try {
    auto manager = st_system_fonts();
    return manager ? new STFonts(std::move(manager), fallback) : nullptr;
  } catch (...) {
    return nullptr;
  }
}
void *scoop_graphics_text_fonts_copy(const void *pointer) {
  try {
    return new STFonts(*static_cast<const STFonts *>(pointer));
  } catch (...) {
    return nullptr;
  }
}
int32_t scoop_graphics_text_fonts_add(void *pointer, const void *bytes,
                                      int64_t length, const char *alias,
                                      int64_t alias_length, int32_t index) {
  try {
    auto fonts = static_cast<STFonts *>(pointer);
    auto data = SkData::MakeWithCopy(bytes, (size_t)length);
    auto faces = st_data_faces(fonts->system, data, index, 1);
    if (faces.empty())
      return -1;
    fonts->entries.push_back(
        {std::move(faces.front()), SkString(alias, (size_t)alias_length)});
    return 1;
  } catch (...) {
    return 0;
  }
}
}
