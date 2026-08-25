#pragma once

#include <windows.h>
#include <cstddef>
#include <string>

#include "AlignCore.h"

struct DialogResult {
    bool accepted = false;
    std::string delimiter = ";";
    std::size_t startOccurrence = 1;
    std::size_t occurrenceCount = 0; // 0 = all from start
    nppalign::OutputFillMode outputFill = nppalign::OutputFillMode::Spaces;
};

DialogResult showDelimiterDialog(HWND owner,
                                 const wchar_t* title,
                                 const std::string& initialDelimiter,
                                 std::size_t initialStartOccurrence,
                                 std::size_t initialOccurrenceCount,
                                 nppalign::OutputFillMode initialOutputFill,
                                 bool showOutputFill);
