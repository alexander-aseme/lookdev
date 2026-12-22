// Style data tests: run without a GPU (ctest, or the style_tests executable).

#include <cstdio>
#include <string>

#include "style/style.h"
#include "style/style_io.h"
#include "style/undo.h"

namespace {

int g_failures = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            ++g_failures;                                                    \
        }                                                                    \
    } while (0)

void everyPresetRoundTrips() {
    for (const auto& preset : style::presets()) {
        style::Style back;
        std::string err;
        CHECK(style::fromJson(style::toJson(preset), back, err));
        if (!(back == preset)) std::fprintf(stderr, "  round trip changed preset '%s'\n", preset.name.c_str());
        CHECK(back == preset);
    }
}

void presetNamesAreUnique() {
    const auto& list = style::presets();
    CHECK(list.size() >= 5);
    for (size_t i = 0; i < list.size(); ++i)
        for (size_t j = i + 1; j < list.size(); ++j) CHECK(list[i].name != list[j].name);
    CHECK(style::findPreset("Ink & Dots") != nullptr);
    CHECK(style::findPreset("no such style") == nullptr);
}

void missingFieldsKeepDefaults() {
    style::Style s;
    std::string err;
    CHECK(style::fromJson(R"({"format":"lookdev-style","version":1,"name":"Partial",
                              "pattern":{"type":"Lines","scale":3}})", s, err));
    style::Style defaults;
    CHECK(s.name == "Partial");
    CHECK(s.pattern == style::Pattern::Lines);
    CHECK(s.patternScale == 3.0f);
    CHECK(s.bands == defaults.bands);
    CHECK(s.background == defaults.background);
    CHECK(s.outline == defaults.outline);
}

void badInputIsRejected() {
    style::Style s;
    s.name = "Unchanged";
    std::string err;
    CHECK(!style::fromJson("not json", s, err));
    CHECK(!style::fromJson(R"({"format":"something-else","version":1})", s, err));
    CHECK(!style::fromJson(R"({"format":"lookdev-style","version":99})", s, err));
    CHECK(!err.empty());
    CHECK(s.name == "Unchanged");  // left untouched on failure

    // Wrong types and unknown enum names are ignored field by field.
    CHECK(style::fromJson(R"({"format":"lookdev-style","version":1,
                              "bands":{"count":42,"softness":"soft"},"pattern":{"type":"Sparkles"}})", s, err));
    CHECK(s.bands == style::kMaxBands);  // clamped
    CHECK(s.bandSoftness == style::Style{}.bandSoftness);
    CHECK(s.pattern == style::Style{}.pattern);
}

void undoRedo() {
    style::UndoStack<int> stack;
    int doc = 0;
    CHECK(!stack.undo(doc));

    stack.push(doc); doc = 1;
    stack.push(doc); doc = 2;
    CHECK(stack.undo(doc) && doc == 1);
    CHECK(stack.undo(doc) && doc == 0);
    CHECK(!stack.undo(doc) && doc == 0);
    CHECK(stack.redo(doc) && doc == 1);

    stack.push(doc); doc = 5;  // a new edit drops the redo history
    CHECK(!stack.canRedo());
    CHECK(stack.undo(doc) && doc == 1);

    style::UndoStack<int> small(3);
    for (int i = 0; i < 10; ++i) small.push(i);
    CHECK(small.undoCount() == 3);
}

}  // namespace

int main() {
    everyPresetRoundTrips();
    presetNamesAreUnique();
    missingFieldsKeepDefaults();
    badInputIsRejected();
    undoRedo();
    if (g_failures == 0) std::printf("All style tests passed.\n");
    return g_failures == 0 ? 0 : 1;
}
