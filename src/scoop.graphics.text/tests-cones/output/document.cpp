#include "include/core/SkDocument.h"
#include "include/core/SkStream.h"
#include "include/docs/SkPDFDocument.h"
#include <cstdlib>
#include <cstring>
#include <memory>
#include <fstream>

struct Output {
  SkDynamicMemoryWStream stream;
  sk_sp<SkDocument> document;
};

extern "C" {
Output *scoop_test_output_create() {
  auto result = std::make_unique<Output>();
  SkPDF::Metadata metadata;
  metadata.allowNoJpegs = true;
  result->document = SkPDF::MakeDocument(&result->stream, metadata);
  return result->document ? result.release() : nullptr;
}
SkCanvas *scoop_test_output_page(Output *output, double width, double height) {
  return output->document->beginPage(width, height);
}
void scoop_test_output_end(Output *output) { output->document->endPage(); }
bool scoop_test_output_finish(Output *output) {
  output->document->close();
  auto bytes = output->stream.detachAsData();
  if (!bytes || bytes->size() < 5 || memcmp(bytes->data(), "%PDF-", 5))
    return false;
#if defined(__APPLE__) || defined(__linux__)
  if (const auto *path = std::getenv("SCOOP_TEST_PDF")) {
    std::ofstream file(path, std::ios::binary);
    file.write(static_cast<const char *>(bytes->data()), bytes->size());
    file.close();
    return file.good();
  }
#endif
  return true;
}
void scoop_test_output_drop(Output *output) { delete output; }
}
