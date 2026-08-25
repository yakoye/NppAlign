#pragma once

#include <cstddef>
#include <string>

namespace nppalign {

enum class OutputFillMode {
    Spaces = 0,
    Tabs = 1,
    TabsAndSpaces = 2,
};

struct AlignOptions {
    std::string delimiter;

    // 1-based delimiter occurrence to start aligning from.
    // Example: startOccurrence=3 means the first two delimiters in each line
    // are left inside the prefix and alignment begins at the third delimiter.
    std::size_t startOccurrence = 1;

    // 0 = align every delimiter from startOccurrence to the end of the line.
    // N > 0 = align at most N delimiters starting at startOccurrence.
    std::size_t occurrenceCount = 0;

    bool trimFields = true;
    unsigned tabWidth = 4;

    // Used by the special delimiter input "\\s" (Whitespace button).
    // Whitespace mode treats one-or-more ASCII spaces and/or Tabs as ONE
    // logical delimiter run: [ \t]+.
    unsigned whitespaceOutputGap = 2;

    // Controls the characters inserted when Whitespace (\\s) mode rebuilds
    // an aligned gap. Explicit Space mode remains space-only for stability.
    OutputFillMode outputFill = OutputFillMode::Spaces;
};

std::string alignText(const std::string& text, const AlignOptions& options);
std::string shrinkText(const std::string& text, const AlignOptions& options);
std::string decodeDelimiter(const std::string& input);
bool isWhitespaceRunDelimiter(const std::string& input);
bool isSpaceRunDelimiter(const std::string& input);
std::size_t displayWidthUtf8(const std::string& text, unsigned tabWidth = 4);

} // namespace nppalign
