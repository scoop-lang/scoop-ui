// Match the bundled ICU build used by Skia.
#define U_DISABLE_RENAMING 1
#include "../shared/text.h"
#include "include/core/SkFontArguments.h"
#include "include/core/SkFontMgr.h"
#include "include/core/SkStream.h"
#include "include/ports/SkFontMgr_directory.h"
#include <cstring>
#include <native_drawing/drawing_text_typography.h>
#include <unicode/uloc.h>

namespace {
struct Language {
  std::string language, script, region;

  explicit Language(const char *tag) {
    if (!tag || !*tag)
      return;
    UErrorCode error = U_ZERO_ERROR;
    char locale[ULOC_FULLNAME_CAPACITY], expanded[ULOC_FULLNAME_CAPACITY];
    int32_t parsed = 0;
    uloc_forLanguageTag(tag, locale, sizeof(locale), &parsed, &error);
    if (U_FAILURE(error) || static_cast<size_t>(parsed) != strlen(tag))
      return;
    char value[ULOC_FULLNAME_CAPACITY];
    uloc_getLanguage(locale, value, sizeof(value), &error);
    if (U_FAILURE(error))
      return;
    language = value;
    uloc_getCountry(locale, value, sizeof(value), &error);
    if (U_FAILURE(error))
      return;
    region = value;
    uloc_addLikelySubtags(locale, expanded, sizeof(expanded), &error);
    if (U_FAILURE(error))
      return;
    uloc_getScript(expanded, value, sizeof(value), &error);
    if (U_SUCCESS(error))
      script = value;
  }

  bool accepts(const Language &requested) const {
    return (!language.empty() || !script.empty()) &&
           (language.empty() || language == requested.language) &&
           (script.empty() || script == requested.script) &&
           (region.empty() || region == requested.region);
  }
};

struct StyleSet final : SkFontStyleSet {
  struct Entry {
    sk_sp<SkTypeface> face;
    SkFontStyle style;
    SkString name;
  };
  std::vector<Entry> entries;
  int fixedWeight = 0;
  int count() override { return static_cast<int>(entries.size()); }
  void getStyle(int index, SkFontStyle *style, SkString *name) override {
    if (style)
      *style = entries[index].style;
    if (name)
      *name = entries[index].name;
  }
  sk_sp<SkTypeface> createTypeface(int index) override {
    return entries[index].face;
  }
  sk_sp<SkTypeface> matchStyle(const SkFontStyle &requested) override {
    const SkFontStyle style(fixedWeight ? fixedWeight : requested.weight(),
                            requested.width(), requested.slant());
    auto face = matchStyleCSS3(style);
    if (!face)
      return nullptr;
    const int count = face->getVariationDesignParameters({});
    if (count <= 0)
      return face;
    std::vector<SkFontParameters::Variation::Axis> axes(count);
    std::vector<SkFontArguments::VariationPosition::Coordinate> coordinates(
        count);
    if (face->getVariationDesignParameters({axes.data(), axes.size()}) !=
            count ||
        face->getVariationDesignPosition(
            {coordinates.data(), coordinates.size()}) != count)
      return face;
    static const float widths[] = {50,     62.5f, 75,  87.5f, 100,
                                   112.5f, 125,   150, 200};
    for (auto &coordinate : coordinates) {
      auto axis =
          std::find_if(axes.begin(), axes.end(), [&](const auto &value) {
            return value.tag == coordinate.axis;
          });
      if (axis == axes.end())
        continue;
      float value = coordinate.value;
      if (coordinate.axis == SkSetFourByteTag('w', 'g', 'h', 't'))
        value = style.weight();
      else if (coordinate.axis == SkSetFourByteTag('w', 'd', 't', 'h'))
        value = widths[std::clamp(style.width(), 1, 9) - 1];
      else if (coordinate.axis == SkSetFourByteTag('i', 't', 'a', 'l'))
        value = style.slant() == SkFontStyle::kUpright_Slant ? 0 : 1;
      else if (coordinate.axis == SkSetFourByteTag('s', 'l', 'n', 't'))
        value = style.slant() == SkFontStyle::kUpright_Slant ? 0 : -12;
      coordinate.value = std::clamp(value, axis->min, axis->max);
    }
    SkFontArguments arguments;
    arguments.setVariationDesignPosition({coordinates.data(), count});
    auto clone = face->makeClone(arguments);
    return clone ? std::move(clone) : std::move(face);
  }
};

struct Family {
  SkString name;
  sk_sp<StyleSet> styles;
};
struct Fallback {
  std::string group, family;
  std::vector<Language> languages;
};

class FontManager final : public SkFontMgr {
  std::vector<sk_sp<SkFontMgr>> directories;
  std::vector<Family> families;
  std::vector<Fallback> fallbacks;

  sk_sp<StyleSet> find(const char *name) const {
    for (const auto &family : families)
      if (family.name.equals(name))
        return family.styles;
    return nullptr;
  }

  sk_sp<SkTypeface> character(const char *family, const SkFontStyle &style,
                              SkUnichar value) const {
    auto set = find(family);
    auto face = set ? set->matchStyle(style) : nullptr;
    return face && face->unicharToGlyph(value) ? std::move(face) : nullptr;
  }

public:
  FontManager() {
    OH_Drawing_FontConfigInfoErrorCode error;
    std::unique_ptr<OH_Drawing_FontConfigInfo,
                    decltype(&OH_Drawing_DestroySystemFontConfigInfo)>
        config(OH_Drawing_GetSystemFontConfigInfo(&error),
               OH_Drawing_DestroySystemFontConfigInfo);
    if (!config)
      throw std::runtime_error("system font configuration is unavailable");
    for (size_t directory = 0; directory < config->fontDirSize; ++directory) {
      auto manager =
          SkFontMgr_New_Custom_Directory(config->fontDirSet[directory]);
      if (!manager)
        continue;
      for (int index = 0; index < manager->countFamilies(); ++index) {
        SkString name;
        manager->getFamilyName(index, &name);
        if (name.isEmpty())
          continue;
        auto styles = find(name.c_str());
        if (!styles) {
          styles = sk_make_sp<StyleSet>();
          families.push_back({name, styles});
        }
        auto source = manager->createStyleSet(index);
        for (int style = 0; style < source->count(); ++style) {
          auto face = source->createTypeface(style);
          if (!face || !face->countGlyphs())
            continue;
          StyleSet::Entry entry = {std::move(face), {}, {}};
          source->getStyle(style, &entry.style, &entry.name);
          styles->entries.push_back(std::move(entry));
        }
      }
      directories.push_back(std::move(manager));
    }
    if (directories.empty() || families.empty())
      throw std::runtime_error("system fonts are unavailable");
    std::string defaultFamily;
    for (size_t index = 0; index < config->fontGenericInfoSize; ++index) {
      const auto &generic = config->fontGenericInfoSet[index];
      auto styles = find(generic.familyName);
      if (!styles || !styles->count())
        continue;
      if (defaultFamily.empty())
        defaultFamily = generic.familyName;
      for (auto &entry : styles->entries) {
        // Variable fonts carry their own axis weights; adjust legacy static
        // faces.
        if (entry.face->getVariationDesignParameters({}) > 0)
          continue;
        for (size_t adjustment = 0; adjustment < generic.adjustInfoSize;
             ++adjustment) {
          const auto &mapping = generic.adjustInfoSet[adjustment];
          if (entry.style.weight() == mapping.weight) {
            entry.style = SkFontStyle(mapping.to, entry.style.width(),
                                      entry.style.slant());
            break;
          }
        }
      }
      for (size_t alias = 0; alias < generic.aliasInfoSize; ++alias) {
        const auto &mapping = generic.aliasInfoSet[alias];
        if (find(mapping.familyName))
          continue;
        auto selected = sk_make_sp<StyleSet>();
        selected->fixedWeight = mapping.weight;
        if (mapping.weight == 0) {
          selected->entries = styles->entries;
        } else {
          const SkFontStyle style(mapping.weight, SkFontStyle::kNormal_Width,
                                  SkFontStyle::kUpright_Slant);
          if (auto face = styles->matchStyle(style))
            selected->entries.push_back({std::move(face), style, SkString()});
        }
        if (selected->count())
          families.push_back(
              {SkString(mapping.familyName), std::move(selected)});
      }
    }
    // The first generic family is the system's default sans family when it has
    // no alias.
    if (!find("sans-serif") && !defaultFamily.empty())
      families.push_back({SkString("sans-serif"), find(defaultFamily.c_str())});
    for (size_t index = 0; index < config->fallbackGroupSize; ++index) {
      const auto &group = config->fallbackGroupSet[index];
      for (size_t item = 0; item < group.fallbackInfoSize; ++item) {
        const auto &entry = group.fallbackInfoSet[item];
        Fallback fallback = {
            group.groupName ? group.groupName : "", entry.familyName, {}};
        std::string tags = entry.language ? entry.language : "";
        for (size_t start = 0; start < tags.size();) {
          size_t end = tags.find(',', start);
          auto tag =
              tags.substr(start, end == std::string::npos ? end : end - start);
          fallback.languages.emplace_back(tag.c_str());
          start = end == std::string::npos ? tags.size() : end + 1;
        }
        fallbacks.push_back(std::move(fallback));
      }
    }
    for (const char *name : {"sans-serif", "serif", "monospace"}) {
      auto styles = find(name);
      if (!styles || !styles->count())
        throw std::runtime_error("system generic font is unavailable");
    }
  }

protected:
  int onCountFamilies() const override {
    return static_cast<int>(families.size());
  }
  void onGetFamilyName(int index, SkString *name) const override {
    *name = families[index].name;
  }
  sk_sp<SkFontStyleSet> onCreateStyleSet(int index) const override {
    return families[index].styles;
  }
  sk_sp<SkFontStyleSet> onMatchFamily(const char name[]) const override {
    return find(name ? name : "sans-serif");
  }
  sk_sp<SkTypeface>
  onMatchFamilyStyle(const char name[],
                     const SkFontStyle &style) const override {
    auto set = onMatchFamily(name);
    return set ? set->matchStyle(style) : nullptr;
  }
  sk_sp<SkTypeface>
  onMatchFamilyStyleCharacter(const char name[], const SkFontStyle &style,
                              const char *tags[], int count,
                              SkUnichar value) const override {
    if (auto face = character(name ? name : "sans-serif", style, value))
      return face;
    for (int language = count - 1; language >= -1; --language) {
      Language requested(language < 0 ? "" : tags[language]);
      for (const auto &entry : fallbacks) {
        if (!entry.group.empty() && (!name || entry.group != name))
          continue;
        if (language >= 0 &&
            std::none_of(entry.languages.begin(), entry.languages.end(),
                         [&](const Language &candidate) {
                           return candidate.accepts(requested);
                         }))
          continue;
        if (auto face = character(entry.family.c_str(), style, value))
          return face;
      }
    }
    return nullptr;
  }
  sk_sp<SkTypeface> onMakeFromData(sk_sp<SkData> bytes,
                                   int index) const override {
    return directories.front()->makeFromData(std::move(bytes), index);
  }
  sk_sp<SkTypeface> onMakeFromStreamIndex(std::unique_ptr<SkStreamAsset> stream,
                                          int index) const override {
    return directories.front()->makeFromStream(std::move(stream), index);
  }
  sk_sp<SkTypeface>
  onMakeFromStreamArgs(std::unique_ptr<SkStreamAsset> stream,
                       const SkFontArguments &args) const override {
    return directories.front()->makeFromStream(std::move(stream), args);
  }
  sk_sp<SkTypeface> onMakeFromFile(const char path[],
                                   int index) const override {
    return directories.front()->makeFromFile(path, index);
  }
  sk_sp<SkTypeface> onLegacyMakeTypeface(const char name[],
                                         SkFontStyle style) const override {
    auto face = onMatchFamilyStyle(name, style);
    return face ? std::move(face) : onMatchFamilyStyle(nullptr, style);
  }
};
} // namespace

sk_sp<SkFontMgr> st_system_fonts() { return sk_make_sp<FontManager>(); }

SkString st_system_family(int category) {
  static const char *names[] = {"sans-serif", "serif", "monospace"};
  if (category < 0 || category >= 3)
    throw std::invalid_argument("invalid system font category");
  return SkString(names[category]);
}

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
