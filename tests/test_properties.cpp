#include "AlignCore.h"

#include <algorithm>
#include <cassert>
#include <iostream>
#include <random>
#include <string>
#include <vector>

using namespace nppalign;

static std::string stripSpaceTab(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) if (c != ' ' && c != '\t') out += c;
    return out;
}

int main() {
    std::mt19937_64 rng(0x4E5050414C49474EULL); // "NPPALIGN"
    const std::vector<std::string> delimiters = {
        ";", "=", ":", "|", ",", "=>", "::", "\\t", "\\s", " "
    };
    const std::string alphabet = "abcXYZ012_;=:|,>    \t";

    // Deterministic randomized regression. The important invariants are:
    // 1) Align is idempotent.
    // 2) Shrink is idempotent.
    // 3) Neither operation changes non-space/tab bytes or line endings.
    for (int t = 0; t < 50000; ++t) {
        const int lineCount = 1 + static_cast<int>(rng() % 8);
        std::string input;
        for (int line = 0; line < lineCount; ++line) {
            const int n = static_cast<int>(rng() % 80);
            for (int i = 0; i < n; ++i) input += alphabet[rng() % alphabet.size()];
            if (line + 1 < lineCount) {
                const auto e = rng() % 6;
                input += (e == 0 ? "\r\n" : (e == 1 ? "\r" : "\n"));
            }
        }

        AlignOptions o;
        o.delimiter = delimiters[rng() % delimiters.size()];
        o.startOccurrence = 1 + static_cast<std::size_t>(rng() % 6);
        o.occurrenceCount = static_cast<std::size_t>(rng() % 5);
        o.tabWidth = 1u + static_cast<unsigned>(rng() % 8);
        o.outputFill = static_cast<OutputFillMode>(rng() % 3);

        const auto a1 = alignText(input, o);
        const auto a2 = alignText(a1, o);
        const auto s1 = shrinkText(a1, o);
        const auto s2 = shrinkText(s1, o);

        if (a1 != a2) {
            std::cerr << "Align idempotency failure at case " << t
                      << " delim=[" << o.delimiter << "] start=" << o.startOccurrence
                      << " count=" << o.occurrenceCount << " tabWidth=" << o.tabWidth
                      << " fill=" << static_cast<int>(o.outputFill) << "\n"
                      << "INPUT:\n" << input << "\nA1:\n" << a1 << "\nA2:\n" << a2 << "\n";
            return 2;
        }
        if (s1 != s2) {
            std::cerr << "Shrink idempotency failure at case " << t << "\n";
            return 3;
        }
        assert(stripSpaceTab(a1) == stripSpaceTab(input));
        assert(stripSpaceTab(s1) == stripSpaceTab(input));
    }

    std::cout << "NppAlign property tests passed (50000 cases)\n";
    return 0;
}
