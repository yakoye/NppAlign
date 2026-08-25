#include "AlignCore.h"

#include <algorithm>
#include <cassert>
#include <iostream>
#include <string>

using namespace nppalign;

static std::string stripSpaceTab(const std::string& s) {
    std::string out;
    for (char c : s) if (c != ' ' && c != '\t') out += c;
    return out;
}

static std::size_t hexValueColumn(const std::string& line, unsigned tabWidth) {
    const auto pos = line.find("0x");
    assert(pos != std::string::npos);
    return displayWidthUtf8(line.substr(0, pos), tabWidth);
}

int main() {
    // Leading indentation is not a structural delimiter in special Space mode.
    {
        AlignOptions o; o.delimiter = " ";
        const std::string in =
            "    0x0    AAA    Value\n"
            "    0x100  BBBB   Value";
        const auto out = alignText(in, o);
        assert(out.rfind("    0x0", 0) == 0);
        assert(out.find("\n    0x100") != std::string::npos);
        assert(alignText(out, o) == out);
    }

    // Leading/trailing whitespace must not become occurrence #1/#last in \s mode.
    {
        AlignOptions o; o.delimiter = "\\s";
        const std::string in = "\t  A    B    C   \n\t  LONG BB   C   ";
        const auto out = alignText(in, o);
        assert(out.rfind("\t  A", 0) == 0);
        assert(out.size() >= 3 && out.substr(out.size() - 3) == "   ");
        assert(alignText(out, o) == out);
    }

    // Literal delimiter must preserve indentation and trailing whitespace not adjacent
    // to a selected boundary.
    {
        AlignOptions o; o.delimiter = "=";
        const std::string in = "    a=1   \n    long_name = 2   ";
        const auto out = alignText(in, o);
        assert(out.rfind("    a", 0) == 0);
        assert(out.substr(out.size() - 3) == "   ");
        assert(alignText(out, o) == out);
    }

    // Regression: consecutive Tab delimiters before the selected Nth Tab must not
    // be trimmed away or renumbered.
    {
        AlignOptions o; o.delimiter = "\\t"; o.startOccurrence = 4; o.occurrenceCount = 3;
        const std::string in =
            "a\tb\tc\t\td\te\tf\n"
            "long\tbb\tcc\t\tdddd\tee\tff";
        const auto once = alignText(in, o);
        assert(std::count(once.begin(), once.end(), '\t') == std::count(in.begin(), in.end(), '\t'));
        assert(alignText(once, o) == once);
    }

    // Mixed EOLs must survive byte-for-byte.
    {
        AlignOptions o; o.delimiter = ";";
        const std::string in = "a;b\r\nlong;bb\nxx;yy\rzzz;qq";
        const auto out = alignText(in, o);
        std::string inEol, outEol;
        for (char c : in) if (c == '\r' || c == '\n') inEol += c;
        for (char c : out) if (c == '\r' || c == '\n') outEol += c;
        assert(inEol == outEol);
        assert(alignText(out, o) == out);
    }

    // Lines without the requested Nth delimiter remain exactly unchanged.
    {
        AlignOptions o; o.delimiter = ";"; o.startOccurrence = 3;
        const std::string in = "no delimiter\na;b\na;b;c;d\n  untouched  ";
        const auto out = alignText(in, o);
        assert(out.find("no delimiter\n") == 0);
        assert(out.find("\na;b\n") != std::string::npos);
        assert(out.substr(out.size() - 13) == "  untouched  ");
    }

    // Partial occurrence selection preserves later delimiters inside the suffix.
    {
        AlignOptions o; o.delimiter = ";"; o.startOccurrence = 2; o.occurrenceCount = 1;
        const std::string in = "a;b;c;d\naaaa;bb;cc;dd";
        const auto out = alignText(in, o);
        assert(out.find("c;d") != std::string::npos);
        assert(out.find("cc;dd") != std::string::npos);
        assert(alignText(out, o) == out);
    }

    // Multi-character delimiter Align and Shrink are both stable. Shrink deliberately
    // keeps one protective space around multi-char delimiters to prevent match shifts.
    {
        AlignOptions o; o.delimiter = "::";
        const std::string in = "a::b:::c\nlong::bb::cc";
        const auto aligned = alignText(in, o);
        assert(alignText(aligned, o) == aligned);
        const auto shrunk = shrinkText(aligned, o);
        assert(shrinkText(shrunk, o) == shrunk);
        assert(stripSpaceTab(shrunk) == stripSpaceTab(in));
    }

    // Adjacent delimiters / empty fields stay valid and stable.
    {
        AlignOptions o; o.delimiter = ";";
        const std::string in = "a;;c\nlong;b;";
        const auto out = alignText(in, o);
        assert(std::count(out.begin(), out.end(), ';') == 4);
        assert(alignText(out, o) == out);
    }

    // Space and \s modes are stable when starting at an Nth logical gap.
    {
        AlignOptions s; s.delimiter = " "; s.startOccurrence = 3; s.occurrenceCount = 2;
        const std::string in = "a   b      c d   e\naaaa b cccc   d e";
        const auto out = alignText(in, s);
        assert(alignText(out, s) == out);
        assert(shrinkText(shrinkText(out, s), s) == shrinkText(out, s));

        AlignOptions ws; ws.delimiter = "\\s"; ws.startOccurrence = 2; ws.occurrenceCount = 2;
        const std::string in2 = "a  bb\t c  d\naaaa b   cccc\t d";
        const auto out2 = alignText(in2, ws);
        assert(alignText(out2, ws) == out2);
    }

    // CJK, combining marks, variation selector and emoji should not crash width logic.
    {
        assert(displayWidthUtf8("寄存器") == 6);
        assert(displayWidthUtf8("e\xCC\x81") == 1); // e + combining acute
        assert(displayWidthUtf8("A\xEF\xB8\x8F") == 1); // variation selector ignored
        assert(displayWidthUtf8("😀") == 2);
    }

    // Invalid/no-op inputs.
    {
        AlignOptions o; o.delimiter = "";
        assert(alignText("a=b", o) == "a=b");
        o.delimiter = "\\n";
        assert(alignText("a\nb", o) == "a\nb");
        o.delimiter = ";"; o.startOccurrence = 99;
        assert(alignText("a;b", o) == "a;b");
    }

    // Long lines: no truncation and no non-whitespace mutation.
    {
        AlignOptions o; o.delimiter = ";";
        std::string in(10000, 'A');
        in += ";x\nB;y";
        const auto out = alignText(in, o);
        assert(stripSpaceTab(out) == stripSpaceTab(in));
        assert(alignText(out, o) == out);
    }


    // User-reported register-table shape: address/name/value must never gain or lose
    // non-whitespace characters while Space alignment is applied repeatedly.
    {
        AlignOptions o; o.delimiter = " ";
        const std::string in =
            "0x200      IATU_REGION_CTRL_1_OFF_OUTBO   Value\n"
            "0x20400    IATU_REGION_CTRL_2_OFF_OUTBO      Value\n"
            "0x208      IATU_LWR_BASE_ADDR_OFF_OUTBO Value\n"
            "0x20c0     IATU_UPPER_BASE_ADDR_OFF_OUTBO       Value\n"
            "0x3140     IATU_LWR_TARGET_ADDR_OFF_INBO Value";
        const auto out = alignText(in, o);
        assert(stripSpaceTab(out) == stripSpaceTab(in));
        assert(out.find("0x20400") != std::string::npos);
        assert(out.find("0x20c0") != std::string::npos);
        assert(out.find("0x3140") != std::string::npos);
        assert(alignText(out, o) == out);
    }

    // Exact user-reported PCIe module-offset sample: whitespace between the
    // symbol and the hex value is inconsistent (1 space / many spaces / Tab /
    // Space+Tab). In \\s mode every row must still land on the same value column.
    {
        AlignOptions o; o.delimiter = "\\s"; o.occurrenceCount = 1;
        const std::string in =
            "PF0_TYPE0_HDR 0x0\n"
            "PF0_PM_CAP 0x40\n"
            "PF0_MSI_CAP 0x50\n"
            "PF0_PCIE_CAP 0x70\n"
            "PF0_MSIX_CAP 0xb0\n"
            "PF0_AER_CAP  \t0x100\n"
            "PF0_SPCIE_CAP 0x148\n"
            "PF0_PL16G_CAP 0x178\n"
            "PF0_MARGIN_CAP  \t0x1a8\n"
            "PF0_PL32G_CAP 0x1f0\n"
            "PF0_L1SUB_CAP 0x220\n"
            "PF0_RAS_DES_CAP 0x230\n"
            "PF0_DLINK_CAP 0x330\n"
            "PF0_VSECDMA_CAP 0x33c\n"
            "PF0_RESBAR_CAP 0x354\n"
            "PF0_PORT_LOGIC  \t0x700\n"
            "\n"
            "PF0_TYPE0_HDR_DBI2 0x100000\n"
            "PF0_PCIE_CAP_DBI2 0x100070\n"
            "PF0_MSIX_CAP_DBI2 \t0x1000b0\n"
            "PF0_ATU_CAP  \t0x300000\n"
            "PF0_HDMA_CAP 0x380000";
        const std::string expected =
            "PF0_TYPE0_HDR       0x0\n"
            "PF0_PM_CAP          0x40\n"
            "PF0_MSI_CAP         0x50\n"
            "PF0_PCIE_CAP        0x70\n"
            "PF0_MSIX_CAP        0xb0\n"
            "PF0_AER_CAP         0x100\n"
            "PF0_SPCIE_CAP       0x148\n"
            "PF0_PL16G_CAP       0x178\n"
            "PF0_MARGIN_CAP      0x1a8\n"
            "PF0_PL32G_CAP       0x1f0\n"
            "PF0_L1SUB_CAP       0x220\n"
            "PF0_RAS_DES_CAP     0x230\n"
            "PF0_DLINK_CAP       0x330\n"
            "PF0_VSECDMA_CAP     0x33c\n"
            "PF0_RESBAR_CAP      0x354\n"
            "PF0_PORT_LOGIC      0x700\n"
            "\n"
            "PF0_TYPE0_HDR_DBI2  0x100000\n"
            "PF0_PCIE_CAP_DBI2   0x100070\n"
            "PF0_MSIX_CAP_DBI2   0x1000b0\n"
            "PF0_ATU_CAP         0x300000\n"
            "PF0_HDMA_CAP        0x380000";
        const auto out = alignText(in, o);
        assert(out == expected);
        assert(alignText(out, o) == out);
        assert(stripSpaceTab(out) == stripSpaceTab(in));
    }


    // Exact PCIe module-offset sample must also align visually with Tab-only and
    // Tab+Space output. The value column is checked in display columns, not bytes.
    {
        const std::string in =
            "PF0_TYPE0_HDR 0x0\n"
            "PF0_PM_CAP 0x40\n"
            "PF0_AER_CAP  \t0x100\n"
            "PF0_MARGIN_CAP  \t0x1a8\n"
            "PF0_TYPE0_HDR_DBI2 0x100000\n"
            "PF0_MSIX_CAP_DBI2 \t0x1000b0\n"
            "PF0_ATU_CAP  \t0x300000\n"
            "PF0_HDMA_CAP 0x380000";

        for (const auto mode : {OutputFillMode::Tabs, OutputFillMode::TabsAndSpaces}) {
            AlignOptions o;
            o.delimiter = "\\s";
            o.occurrenceCount = 1;
            o.outputFill = mode;
            o.tabWidth = 4;
            const auto out = alignText(in, o);
            assert(alignText(out, o) == out);
            assert(stripSpaceTab(out) == stripSpaceTab(in));

            std::size_t expectedColumn = static_cast<std::size_t>(-1);
            std::size_t pos = 0;
            while (pos <= out.size()) {
                const auto eol = out.find('\n', pos);
                const std::string line = out.substr(pos, eol == std::string::npos ? std::string::npos : eol - pos);
                if (!line.empty()) {
                    const auto col = hexValueColumn(line, o.tabWidth);
                    if (expectedColumn == static_cast<std::size_t>(-1)) expectedColumn = col;
                    assert(col == expectedColumn);
                }
                if (eol == std::string::npos) break;
                pos = eol + 1;
            }
        }
    }

    std::cout << "NppAlign regression tests passed\n";
    return 0;
}
