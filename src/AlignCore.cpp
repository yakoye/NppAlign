#include "AlignCore.h"

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

namespace nppalign {
namespace {

bool isTrimChar(char c, bool trimTabs) {
    return c == ' ' || (trimTabs && c == '\t');
}

std::string trimLeftAsciiSpace(std::string_view s, bool trimTabs) {
    std::size_t begin = 0;
    while (begin < s.size() && isTrimChar(s[begin], trimTabs)) ++begin;
    return std::string(s.substr(begin));
}

std::string trimRightAsciiSpace(std::string_view s, bool trimTabs) {
    std::size_t end = s.size();
    while (end > 0 && isTrimChar(s[end - 1], trimTabs)) --end;
    return std::string(s.substr(0, end));
}

std::string trimBothAsciiSpace(std::string_view s, bool trimTabs) {
    std::size_t begin = 0;
    std::size_t end = s.size();
    while (begin < end && isTrimChar(s[begin], trimTabs)) ++begin;
    while (end > begin && isTrimChar(s[end - 1], trimTabs)) --end;
    return std::string(s.substr(begin, end - begin));
}

// Preserve each line's original EOL independently. This avoids rewriting mixed
// CRLF/LF selections merely because alignment was requested.
struct Lines {
    std::vector<std::string> values;
    std::vector<std::string> eols;
};

Lines splitLines(const std::string& text) {
    Lines out;
    if (text.empty()) {
        out.values.emplace_back();
        out.eols.emplace_back();
        return out;
    }

    std::size_t pos = 0;
    while (pos < text.size()) {
        std::size_t eolPos = pos;
        while (eolPos < text.size() && text[eolPos] != '\r' && text[eolPos] != '\n') ++eolPos;

        out.values.emplace_back(text.substr(pos, eolPos - pos));
        if (eolPos == text.size()) {
            out.eols.emplace_back();
            break;
        }

        if (text[eolPos] == '\r' && eolPos + 1 < text.size() && text[eolPos + 1] == '\n') {
            out.eols.emplace_back("\r\n");
            pos = eolPos + 2;
        } else {
            out.eols.emplace_back(1, text[eolPos]);
            pos = eolPos + 1;
        }
    }
    return out;
}

std::string joinLines(const Lines& lines) {
    std::string out;
    for (std::size_t i = 0; i < lines.values.size(); ++i) {
        out += lines.values[i];
        if (i < lines.eols.size()) out += lines.eols[i];
    }
    return out;
}

struct Span {
    std::size_t begin = 0;
    std::size_t end = 0; // one-past-end
};

std::vector<Span> findLiteralSpans(const std::string& line, const std::string& delim) {
    std::vector<Span> spans;
    if (delim.empty()) return spans;
    std::size_t pos = 0;
    while (pos <= line.size()) {
        const auto found = line.find(delim, pos);
        if (found == std::string::npos) break;
        spans.push_back({found, found + delim.size()});
        pos = found + delim.size();
    }
    return spans;
}

// Special whitespace modes deliberately ignore leading/trailing whitespace.
// A leading indent is not a column separator, and counting it as occurrence #1
// would shift all requested Nth-delimiter operations by one.
std::vector<Span> findWhitespaceRunSpans(const std::string& line) {
    std::vector<Span> spans;
    std::size_t i = 0;
    while (i < line.size()) {
        if (line[i] != ' ' && line[i] != '\t') {
            ++i;
            continue;
        }

        const std::size_t begin = i;
        while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;

        // Leading/trailing whitespace is indentation/margin, not a column boundary.
        if (begin == 0 || i == line.size()) continue;

        // One-or-more consecutive spaces/Tabs form ONE logical delimiter.
        spans.push_back({begin, i});
    }
    return spans;
}

std::vector<Span> findSpaceRunSpans(const std::string& line) {
    std::vector<Span> spans;
    std::size_t i = 0;
    while (i < line.size()) {
        if (line[i] != ' ') {
            ++i;
            continue;
        }

        const std::size_t begin = i;
        while (i < line.size() && line[i] == ' ') ++i;
        if (begin == 0 || i == line.size()) continue;

        // One-or-more consecutive spaces form ONE logical delimiter.
        spans.push_back({begin, i});
    }
    return spans;
}

std::vector<Span> selectedSpans(const std::vector<Span>& spans,
                                std::size_t startOccurrence,
                                std::size_t occurrenceCount) {
    std::vector<Span> out;
    if (startOccurrence == 0) startOccurrence = 1;
    const std::size_t startIndex = startOccurrence - 1;
    if (startIndex >= spans.size()) return out;

    const std::size_t endIndex = occurrenceCount == 0
        ? spans.size()
        : std::min(spans.size(), startIndex + occurrenceCount);
    out.insert(out.end(), spans.begin() + static_cast<std::ptrdiff_t>(startIndex),
               spans.begin() + static_cast<std::ptrdiff_t>(endIndex));
    return out;
}

struct ParsedRow {
    bool matched = false;
    std::vector<std::string> fields;
};

// Literal delimiters: normalize whitespace only immediately adjacent to the
// selected delimiters. Preserve indentation before the first selected boundary
// and trailing whitespace after the last selected boundary.
ParsedRow parseLiteralSelectedBoundaries(const std::string& line,
                                         const std::vector<Span>& spans,
                                         const AlignOptions& options,
                                         const std::string& delim) {
    ParsedRow row;
    const auto chosen = selectedSpans(spans, options.startOccurrence, options.occurrenceCount);
    if (chosen.empty()) return row;

    row.matched = true;
    // If Tab itself is the delimiter, adjacent unselected Tabs are real column
    // separators (including empty columns) and must never be trimmed away.
    const bool trimTabs = delim.find('\t') == std::string::npos;
    std::size_t pos = 0;
    row.fields.reserve(chosen.size() + 1);
    for (std::size_t idx = 0; idx < chosen.size(); ++idx) {
        const auto& span = chosen[idx];
        const std::string_view part(line.data() + pos, span.begin - pos);
        if (!options.trimFields) row.fields.emplace_back(part);
        else if (idx == 0) row.fields.push_back(trimRightAsciiSpace(part, trimTabs));
        else row.fields.push_back(trimBothAsciiSpace(part, trimTabs));
        pos = span.end;
    }

    const std::string_view tail(line.data() + pos, line.size() - pos);
    row.fields.push_back(options.trimFields ? trimLeftAsciiSpace(tail, trimTabs) : std::string(tail));
    return row;
}

// Whitespace delimiters: the whitespace span itself is the alignment gap, so
// fields must be kept byte-for-byte. Padding is emitted into the gap rather
// than appended to a field; this makes repeated alignment idempotent.
ParsedRow parseWhitespaceSelectedBoundaries(const std::string& line,
                                            const std::vector<Span>& spans,
                                            const AlignOptions& options) {
    ParsedRow row;
    const auto chosen = selectedSpans(spans, options.startOccurrence, options.occurrenceCount);
    if (chosen.empty()) return row;

    row.matched = true;
    std::size_t pos = 0;
    row.fields.reserve(chosen.size() + 1);
    for (const auto& span : chosen) {
        row.fields.emplace_back(line.substr(pos, span.begin - pos));
        pos = span.end;
    }
    row.fields.emplace_back(line.substr(pos));
    return row;
}

bool isCombining(std::uint32_t cp) {
    return (cp >= 0x0300 && cp <= 0x036F) ||
           (cp >= 0x1AB0 && cp <= 0x1AFF) ||
           (cp >= 0x1DC0 && cp <= 0x1DFF) ||
           (cp >= 0x20D0 && cp <= 0x20FF) ||
           (cp >= 0xFE20 && cp <= 0xFE2F) ||
           (cp >= 0xFE00 && cp <= 0xFE0F) ||
           (cp >= 0xE0100 && cp <= 0xE01EF) ||
           cp == 0x200D;
}

bool isWide(std::uint32_t cp) {
    return (cp >= 0x1100 && cp <= 0x115F) ||
           cp == 0x2329 || cp == 0x232A ||
           (cp >= 0x2E80 && cp <= 0xA4CF && cp != 0x303F) ||
           (cp >= 0xAC00 && cp <= 0xD7A3) ||
           (cp >= 0xF900 && cp <= 0xFAFF) ||
           (cp >= 0xFE10 && cp <= 0xFE19) ||
           (cp >= 0xFE30 && cp <= 0xFE6F) ||
           (cp >= 0xFF00 && cp <= 0xFF60) ||
           (cp >= 0xFFE0 && cp <= 0xFFE6) ||
           (cp >= 0x1F300 && cp <= 0x1FAFF) ||
           (cp >= 0x20000 && cp <= 0x3FFFD);
}

std::uint32_t nextCodePoint(const std::string& s, std::size_t& i) {
    const auto c0 = static_cast<unsigned char>(s[i++]);
    if (c0 < 0x80) return c0;
    if ((c0 >> 5) == 0x6 && i < s.size()) {
        const auto c1 = static_cast<unsigned char>(s[i++]);
        return (static_cast<std::uint32_t>(c0 & 0x1F) << 6) | static_cast<std::uint32_t>(c1 & 0x3F);
    }
    if ((c0 >> 4) == 0xE && i + 1 < s.size()) {
        const auto c1 = static_cast<unsigned char>(s[i++]);
        const auto c2 = static_cast<unsigned char>(s[i++]);
        return (static_cast<std::uint32_t>(c0 & 0x0F) << 12) |
               (static_cast<std::uint32_t>(c1 & 0x3F) << 6) |
               static_cast<std::uint32_t>(c2 & 0x3F);
    }
    if ((c0 >> 3) == 0x1E && i + 2 < s.size()) {
        const auto c1 = static_cast<unsigned char>(s[i++]);
        const auto c2 = static_cast<unsigned char>(s[i++]);
        const auto c3 = static_cast<unsigned char>(s[i++]);
        return (static_cast<std::uint32_t>(c0 & 0x07) << 18) |
               (static_cast<std::uint32_t>(c1 & 0x3F) << 12) |
               (static_cast<std::uint32_t>(c2 & 0x3F) << 6) |
               static_cast<std::uint32_t>(c3 & 0x3F);
    }
    return 0xFFFD;
}

std::size_t advanceColumnUtf8(const std::string& text, std::size_t column, unsigned tabWidth) {
    std::size_t i = 0;
    while (i < text.size()) {
        if (text[i] == '\t') {
            const auto tw = std::max(1u, tabWidth);
            column += tw - (column % tw);
            ++i;
            continue;
        }
        const auto cp = nextCodePoint(text, i);
        if (isCombining(cp)) continue;
        column += isWide(cp) ? 2u : 1u;
    }
    return column;
}

std::string padRight(const std::string& s, std::size_t width, unsigned tabWidth) {
    const auto current = displayWidthUtf8(s, tabWidth);
    if (current >= width) return s;
    return s + std::string(width - current, ' ');
}

std::string literalSeparatorForOutput(const std::string& delim) {
    if (delim == "\t") return "\t";
    return " " + delim + " ";
}

std::string rebuildLiteralAligned(const std::vector<std::string>& fields,
                                  const std::vector<std::size_t>& widths,
                                  const std::string& outputSeparator,
                                  unsigned tabWidth) {
    if (fields.size() < 2) return fields.empty() ? std::string() : fields[0];
    std::string out;
    for (std::size_t i = 0; i < fields.size(); ++i) {
        if (i + 1 < fields.size()) {
            out += padRight(fields[i], widths[i], tabWidth);
            out += outputSeparator;
        } else {
            out += fields[i];
        }
    }
    return out;
}

std::string rebuildLiteralShrunk(const std::vector<std::string>& fields,
                                 const std::string& outputSeparator) {
    if (fields.empty()) return {};
    std::string out = fields[0];
    for (std::size_t i = 1; i < fields.size(); ++i) {
        out += outputSeparator;
        out += fields[i];
    }
    return out;
}

std::size_t nextTabStop(std::size_t column, unsigned tabWidth) {
    const std::size_t tw = static_cast<std::size_t>(std::max(1u, tabWidth));
    return column + (tw - (column % tw));
}

std::size_t roundUpToTabStop(std::size_t column, unsigned tabWidth) {
    const std::size_t tw = static_cast<std::size_t>(std::max(1u, tabWidth));
    const std::size_t rem = column % tw;
    return rem == 0 ? column : column + (tw - rem);
}

std::vector<std::size_t> computeWhitespaceTargets(const std::vector<ParsedRow>& rows,
                                                  std::size_t maxFields,
                                                  unsigned minGap,
                                                  unsigned tabWidth,
                                                  OutputFillMode fillMode) {
    std::vector<std::size_t> targets(maxFields > 0 ? maxFields - 1 : 0, 0);
    minGap = std::max(1u, minGap);

    for (std::size_t boundary = 0; boundary < targets.size(); ++boundary) {
        std::size_t target = 0;
        for (const auto& row : rows) {
            if (!row.matched || row.fields.size() <= boundary + 1) continue;
            const std::size_t startCol = boundary == 0 ? 0 : targets[boundary - 1];
            const std::size_t endCol = advanceColumnUtf8(row.fields[boundary], startCol, tabWidth);
            std::size_t candidate = endCol + static_cast<std::size_t>(minGap);
            if (fillMode == OutputFillMode::Tabs) {
                candidate = roundUpToTabStop(candidate, tabWidth);
            }
            target = std::max(target, candidate);
        }
        if (fillMode == OutputFillMode::Tabs && target != 0) {
            target = roundUpToTabStop(target, tabWidth);
        }
        targets[boundary] = target;
    }
    return targets;
}

std::string makeWhitespaceGap(std::size_t column,
                              std::size_t target,
                              unsigned minGap,
                              unsigned tabWidth,
                              OutputFillMode fillMode,
                              std::size_t& resultingColumn) {
    minGap = std::max(1u, minGap);
    if (target <= column) target = column + static_cast<std::size_t>(minGap);

    std::string gap;
    std::size_t col = column;

    if (fillMode == OutputFillMode::Spaces) {
        gap.append(target - col, ' ');
        col = target;
    } else if (fillMode == OutputFillMode::Tabs) {
        // Tab-only output always targets a real tab stop, so tabs can land on
        // the same visual column without any spaces.
        while (col < target) {
            gap.push_back('\t');
            col = nextTabStop(col, tabWidth);
        }
    } else {
        // Mixed mode uses as many full Tabs as possible without overshooting
        // the target, then finishes with spaces for exact visual alignment.
        while (true) {
            const std::size_t next = nextTabStop(col, tabWidth);
            if (next > target) break;
            gap.push_back('\t');
            col = next;
        }
        if (col < target) {
            gap.append(target - col, ' ');
            col = target;
        }
    }

    resultingColumn = col;
    return gap;
}

std::string rebuildWhitespaceAligned(const std::vector<std::string>& fields,
                                     const std::vector<std::size_t>& targets,
                                     unsigned minGap,
                                     unsigned tabWidth,
                                     OutputFillMode fillMode) {
    if (fields.size() < 2) return fields.empty() ? std::string() : fields[0];
    minGap = std::max(1u, minGap);

    std::string out = fields[0];
    std::size_t col = advanceColumnUtf8(fields[0], 0, tabWidth);
    for (std::size_t boundary = 0; boundary + 1 < fields.size(); ++boundary) {
        std::size_t target = boundary < targets.size()
            ? targets[boundary]
            : col + static_cast<std::size_t>(minGap);
        if (fillMode == OutputFillMode::Tabs) {
            target = roundUpToTabStop(target, tabWidth);
        }

        std::size_t afterGap = col;
        out += makeWhitespaceGap(col, target, minGap, tabWidth, fillMode, afterGap);
        col = afterGap;
        out += fields[boundary + 1];
        col = advanceColumnUtf8(fields[boundary + 1], col, tabWidth);
    }
    return out;
}

std::string rebuildWhitespaceShrunk(const std::vector<std::string>& fields, unsigned gap) {
    if (fields.empty()) return {};
    gap = std::max(1u, gap);
    std::string out = fields[0];
    for (std::size_t i = 1; i < fields.size(); ++i) {
        out.append(gap, ' ');
        out += fields[i];
    }
    return out;
}

} // namespace

std::size_t displayWidthUtf8(const std::string& text, unsigned tabWidth) {
    return advanceColumnUtf8(text, 0, tabWidth);
}

bool isWhitespaceRunDelimiter(const std::string& input) {
    return input == "\\s" || input == "\\ws";
}

bool isSpaceRunDelimiter(const std::string& input) {
    return input == " ";
}

std::string decodeDelimiter(const std::string& input) {
    if (input == "\\t" || input == "TAB" || input == "Tab" || input == "tab") return "\t";
    if (input == "\\n") return "\n";
    return input;
}

std::string alignText(const std::string& text, const AlignOptions& options) {
    if (text.empty()) return text;
    const bool whitespaceMode = isWhitespaceRunDelimiter(options.delimiter);
    const bool spaceRunMode = isSpaceRunDelimiter(options.delimiter);
    const bool specialWhitespace = whitespaceMode || spaceRunMode;
    const std::string delim = decodeDelimiter(options.delimiter);
    if ((!specialWhitespace && (delim.empty() || delim == "\n")) || options.startOccurrence == 0) return text;

    Lines lines = splitLines(text);
    std::vector<ParsedRow> rows(lines.values.size());
    std::size_t maxFields = 0;

    for (std::size_t i = 0; i < lines.values.size(); ++i) {
        const auto spans = whitespaceMode
            ? findWhitespaceRunSpans(lines.values[i])
            : (spaceRunMode ? findSpaceRunSpans(lines.values[i])
                            : findLiteralSpans(lines.values[i], delim));
        rows[i] = specialWhitespace
            ? parseWhitespaceSelectedBoundaries(lines.values[i], spans, options)
            : parseLiteralSelectedBoundaries(lines.values[i], spans, options, delim);
        if (rows[i].matched) maxFields = std::max(maxFields, rows[i].fields.size());
    }
    if (maxFields < 2) return text;

    if (specialWhitespace) {
        const unsigned gap = whitespaceMode ? std::max(1u, options.whitespaceOutputGap) : 1u;
        // Output-fill selection belongs to the mixed Whitespace (\s) mode.
        // Explicit Space mode remains space-only so its own output is always
        // recognized as the same logical delimiter on the next Align.
        const OutputFillMode fillMode = whitespaceMode ? options.outputFill : OutputFillMode::Spaces;
        const auto targets = computeWhitespaceTargets(rows, maxFields, gap, options.tabWidth, fillMode);
        for (std::size_t i = 0; i < lines.values.size(); ++i) {
            if (!rows[i].matched) continue;
            lines.values[i] = rebuildWhitespaceAligned(rows[i].fields, targets, gap, options.tabWidth, fillMode);
        }
    } else {
        std::vector<std::size_t> widths(maxFields - 1, 0);
        for (const auto& row : rows) {
            if (!row.matched) continue;
            for (std::size_t c = 0; c + 1 < row.fields.size(); ++c) {
                widths[c] = std::max(widths[c], displayWidthUtf8(row.fields[c], options.tabWidth));
            }
        }
        const std::string separator = literalSeparatorForOutput(delim);
        for (std::size_t i = 0; i < lines.values.size(); ++i) {
            if (!rows[i].matched) continue;
            lines.values[i] = rebuildLiteralAligned(rows[i].fields, widths, separator, options.tabWidth);
        }
    }
    return joinLines(lines);
}

std::string shrinkText(const std::string& text, const AlignOptions& options) {
    if (text.empty()) return text;
    const bool whitespaceMode = isWhitespaceRunDelimiter(options.delimiter);
    const bool spaceRunMode = isSpaceRunDelimiter(options.delimiter);
    const bool specialWhitespace = whitespaceMode || spaceRunMode;
    const std::string delim = decodeDelimiter(options.delimiter);
    if ((!specialWhitespace && (delim.empty() || delim == "\n")) || options.startOccurrence == 0) return text;

    Lines lines = splitLines(text);
    for (auto& line : lines.values) {
        const auto spans = whitespaceMode
            ? findWhitespaceRunSpans(line)
            : (spaceRunMode ? findSpaceRunSpans(line)
                            : findLiteralSpans(line, delim));
        const auto row = specialWhitespace
            ? parseWhitespaceSelectedBoundaries(line, spans, options)
            : parseLiteralSelectedBoundaries(line, spans, options, delim);
        if (!row.matched) continue;

        if (specialWhitespace) {
            const unsigned gap = whitespaceMode ? std::max(1u, options.whitespaceOutputGap) : 1u;
            line = rebuildWhitespaceShrunk(row.fields, gap);
        } else {
            // For multi-character delimiters, compact concatenation can move
            // the next match boundary (e.g. ": ::" -> ":::"). Keep one
            // protective space around them so occurrence numbering remains
            // stable across repeated Shrink operations. Single-character
            // delimiters can be compacted safely.
            if (delim.size() > 1) line = rebuildLiteralShrunk(row.fields, " " + delim + " ");
            else line = rebuildLiteralShrunk(row.fields, delim);
        }
    }
    return joinLines(lines);
}

} // namespace nppalign
