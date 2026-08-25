#include "AlignCore.h"

#include <cassert>
#include <iostream>

using namespace nppalign;

int main() {
    // 1) Literal delimiter: align every occurrence from the first one.
    {
        AlignOptions o;
        o.delimiter = ";";
        const std::string in =
            "0x0;IATU_REGION_CTRL_1_OFF_OUTBOUND_0;iATU Region Control 1 Register.\n"
            "0x10;IATU_LIMIT_ADDR_OFF_OUTBOUND_0;iATU Limit Address Register.;0xfff";
        const auto out = alignText(in, o);
        assert(out.find("0x0  ;") != std::string::npos);
        assert(out.find("0x10 ;") != std::string::npos);
        assert(out.find("; 0xfff") != std::string::npos);
        assert(shrinkText(out, o) == in);
    }

    // 2) Generalized old "first delimiter only": start=1, count=1.
    {
        AlignOptions o;
        o.delimiter = "=";
        o.occurrenceCount = 1;
        const std::string in = "a=1\nlong_name = 2\nabc=3";
        const std::string expected = "a         = 1\nlong_name = 2\nabc       = 3";
        assert(alignText(in, o) == expected);
    }

    // 3) Start from the third delimiter and continue to the end.
    // The first two ';' characters remain part of the untouched prefix.
    {
        AlignOptions o;
        o.delimiter = ";";
        o.startOccurrence = 3;
        o.occurrenceCount = 0;
        const std::string in =
            "a;b;c;d;e\n"
            "long;bb;ccc;dddd;ee";
        const auto out = alignText(in, o);
        assert(out.find("a;b;c       ; d    ; e") != std::string::npos);
        assert(out.find("long;bb;ccc ; dddd ; ee") != std::string::npos);
        assert(shrinkText(out, o) == in);
    }

    // 4) Start from the second delimiter, align exactly two delimiters.
    // Later delimiters remain inside the suffix and are not reformatted.
    {
        AlignOptions o;
        o.delimiter = ";";
        o.startOccurrence = 2;
        o.occurrenceCount = 2;
        const std::string in =
            "a;b;c;d;e\n"
            "aaaa;bb;cc;ddd;ee";
        const auto out = alignText(in, o);
        assert(out.find("a;b     ; c  ; d;e") != std::string::npos);
        assert(out.find("aaaa;bb ; cc ; ddd;ee") != std::string::npos);
    }

    // 5) Tab remains available as a literal delimiter.
    {
        AlignOptions o;
        o.delimiter = "\\t";
        const std::string in = "0x0\tAAA\tfoo\n0x100\tBBBBBBBB\tbar";
        const auto out = alignText(in, o);
        assert(out.find('\t') != std::string::npos);
    }

    // 6) Whitespace mode (\\s): one-or-more Spaces/Tabs form ONE delimiter run.
    // This is intentionally different from Space mode only in that Tabs are included.
    {
        AlignOptions o;
        o.delimiter = "\\s";
        const std::string in =
            "PF0_TYPE0_HDR 0x0\n"
            "PF0_AER_CAP   \t0x100\n"
            "PF0_MSIX_CAP_DBI2 \t0x1000b0";
        const std::string expected =
            "PF0_TYPE0_HDR      0x0\n"
            "PF0_AER_CAP        0x100\n"
            "PF0_MSIX_CAP_DBI2  0x1000b0";
        const auto out = alignText(in, o);
        assert(out == expected);
        assert(alignText(out, o) == out);
    }

    // 7) Whitespace mode also supports Nth occurrence selection. Each entire
    // mixed Space/Tab run counts as one occurrence.
    {
        AlignOptions o;
        o.delimiter = "\\s";
        o.startOccurrence = 2;
        o.occurrenceCount = 1;
        const std::string in =
            "a  b\t c\n"
            "aaaa b   cccc";
        const std::string expected =
            "a  b    c\n"
            "aaaa b  cccc";
        assert(alignText(in, o) == expected);
    }

    // 8) CJK display width remains double-width for visual alignment.
    {
        assert(displayWidthUtf8("ABC") == 3);
        assert(displayWidthUtf8("寄存器") == 6);
    }

    // 9) Explicit Space mode: one-or-more consecutive spaces are ONE delimiter.
    // This is the regression for v0.1.1-rc1, where each padding space was
    // treated as a separate delimiter and a second alignment exploded columns.
    {
        AlignOptions o;
        o.delimiter = " ";
        const std::string in =
            "0x200      IATU_REGION_CTRL_1_OFF_OUTBO      Value\n"
            "0x20400    IATU_REGION_CTRL_2_OFF_OUTBO      Value\n"
            "0x208      IATU_LWR_BASE_ADDR_OFF_OUTBO       Value";
        const std::string expected =
            "0x200   IATU_REGION_CTRL_1_OFF_OUTBO Value\n"
            "0x20400 IATU_REGION_CTRL_2_OFF_OUTBO Value\n"
            "0x208   IATU_LWR_BASE_ADDR_OFF_OUTBO Value";
        const auto out = alignText(in, o);
        assert(out == expected);
        // Re-running Align must be idempotent; aligned padding is still one gap.
        assert(alignText(out, o) == out);
        assert(shrinkText(out, o) ==
               "0x200 IATU_REGION_CTRL_1_OFF_OUTBO Value\n"
               "0x20400 IATU_REGION_CTRL_2_OFF_OUTBO Value\n"
               "0x208 IATU_LWR_BASE_ADDR_OFF_OUTBO Value");
    }

    // 10) Space mode occurrence counting is by logical whitespace RUN, not by
    // individual space characters.
    {
        AlignOptions o;
        o.delimiter = " ";
        o.startOccurrence = 2;
        o.occurrenceCount = 1;
        const std::string in =
            "a   bb      c\n"
            "aaaa b       cccc";
        const std::string expected =
            "a   bb c\n"
            "aaaa b cccc";
        assert(alignText(in, o) == expected);
    }

    // 11) Register-table style text copied into an Untitled buffer.
    // Space runs must become stable logical columns rather than exploding.
    {
        AlignOptions o;
        o.delimiter = " ";
        const std::string in =
            "0x200      IATU_REGION_CTRL_1_OFF_OUTBO    Value\n"
            "0x204      IATU_REGION_CTRL_2_OFF_OUTBO      Value\n"
            "0x208      IATU_LWR_BASE_ADDR_OFF_OUTBO  Value\n"
            "0x20c      IATU_UPPER_BASE_ADDR_OFF_OUTBO       Value\n"
            "0x210      IATU_LIMIT_ADDR_OFF_OUTBO       Value";
        const auto once = alignText(in, o);
        const auto twice = alignText(once, o);
        assert(once == twice);
        // No line should grow anywhere near the pathological rc1 width.
        std::size_t pos = 0;
        while (pos < once.size()) {
            const auto eol = once.find('\n', pos);
            const auto len = (eol == std::string::npos ? once.size() : eol) - pos;
            assert(len < 80);
            if (eol == std::string::npos) break;
            pos = eol + 1;
        }
    }


    // 12) Output fill can be selected for Space/Whitespace alignment.
    {
        const std::string in = "A 1\nLONG 2";

        AlignOptions spaces;
        spaces.delimiter = "\\s";
        spaces.occurrenceCount = 1;
        spaces.tabWidth = 4;
        spaces.outputFill = OutputFillMode::Spaces;
        assert(alignText(in, spaces) == "A     1\nLONG  2");

        AlignOptions tabs = spaces;
        tabs.outputFill = OutputFillMode::Tabs;
        const std::string tabsExpected = "A\t\t1\nLONG\t2";
        assert(alignText(in, tabs) == tabsExpected);
        assert(alignText(tabsExpected, tabs) == tabsExpected);

        AlignOptions mixed = spaces;
        mixed.outputFill = OutputFillMode::TabsAndSpaces;
        const std::string mixedExpected = "A\t  1\nLONG  2";
        assert(alignText(in, mixed) == mixedExpected);
        assert(alignText(mixedExpected, mixed) == mixedExpected);
    }

    // 13) Tab-only output honors the configured/current editor tab width.
    {
        AlignOptions o;
        o.delimiter = "\\s";
        o.occurrenceCount = 1;
        o.outputFill = OutputFillMode::Tabs;
        o.tabWidth = 8;
        const std::string in = "A 1\nLONGNAME 2";
        const auto out = alignText(in, o);
        // LONGNAME ends at column 8, so minimum gap forces the value column
        // to the next compatible 8-column tab stop: column 16.
        assert(out == "A\t\t1\nLONGNAME\t2");
        assert(alignText(out, o) == out);
    }


    // 14) Multi-column \s alignment remains stable with Tab and mixed output.
    {
        const std::string in = "A B C\nLONG BB CCC";

        AlignOptions tabs;
        tabs.delimiter = "\\s";
        tabs.tabWidth = 4;
        tabs.outputFill = OutputFillMode::Tabs;
        const std::string tabsExpected = "A\t\tB\tC\nLONG\tBB\tCCC";
        assert(alignText(in, tabs) == tabsExpected);
        assert(alignText(tabsExpected, tabs) == tabsExpected);

        AlignOptions mixed = tabs;
        mixed.outputFill = OutputFillMode::TabsAndSpaces;
        const std::string mixedExpected = "A\t  B\t  C\nLONG  BB  CCC";
        assert(alignText(in, mixed) == mixedExpected);
        assert(alignText(mixedExpected, mixed) == mixedExpected);
    }

    std::cout << "NppAlign core tests passed\n";
    return 0;
}
