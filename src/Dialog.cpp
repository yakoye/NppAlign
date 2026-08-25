#include "Dialog.h"
#include "AlignCore.h"

#include <algorithm>
#include <cwchar>
#include <iterator>
#include <string>

namespace {
constexpr int IDC_DELIMITER = 1001;
constexpr int IDC_START = 1002;
constexpr int IDC_COUNT = 1003;
constexpr int IDC_OUTPUT_FILL = 1004;
constexpr int IDC_SEMI = 1010;
constexpr int IDC_EQUAL = 1011;
constexpr int IDC_COLON = 1012;
constexpr int IDC_PIPE = 1013;
constexpr int IDC_COMMA = 1014;
constexpr int IDC_TAB = 1015;
constexpr int IDC_WHITESPACE = 1016;
constexpr int IDC_SPACE = 1017;
constexpr int IDC_OK_BUTTON = 1;
constexpr int IDC_CANCEL_BUTTON = 2;

struct State {
    DialogResult result;
    HWND delimiterEdit = nullptr;
    HWND startEdit = nullptr;
    HWND countEdit = nullptr;
    HWND outputFillCombo = nullptr;
    bool showOutputFill = true;
};

std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring out(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

std::string wideToUtf8(const std::wstring& s) {
    if (s.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<std::size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n, nullptr, nullptr);
    return out;
}

void setEdit(HWND h, const wchar_t* text) {
    SetWindowTextW(h, text);
    SendMessageW(h, EM_SETSEL, 0, -1);
    SetFocus(h);
}

void setUnsigned(HWND h, std::size_t value) {
    wchar_t buf[32]{};
    _snwprintf_s(buf, sizeof(buf) / sizeof(buf[0]), _TRUNCATE, L"%llu", static_cast<unsigned long long>(value));
    SetWindowTextW(h, buf);
}

bool readUnsigned(HWND h, std::size_t& value) {
    wchar_t buf[32]{};
    GetWindowTextW(h, buf, static_cast<int>(std::size(buf)) - 1);
    if (buf[0] == L'\0') return false;
    wchar_t* end = nullptr;
    const unsigned long long v = std::wcstoull(buf, &end, 10);
    if (end == buf || *end != L'\0') return false;
    value = static_cast<std::size_t>(v);
    return true;
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* state = reinterpret_cast<State*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        state = static_cast<State*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
    }

    switch (msg) {
    case WM_CREATE: {
        const auto font = reinterpret_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
        auto mk = [&](const wchar_t* cls, const wchar_t* text, DWORD style,
                      int x, int y, int w, int h, int id) -> HWND {
            HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                                     x, y, w, h, hwnd,
                                     reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                     GetModuleHandleW(nullptr), nullptr);
            SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
            return c;
        };

        mk(L"STATIC", L"界定符（支持单字符、多字符；\\t 表示 Tab）：", 0, 14, 14, 420, 20, 0);
        state->delimiterEdit = mk(L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL,
                                  14, 38, 420, 25, IDC_DELIMITER);
        const auto initial = utf8ToWide(state->result.delimiter);
        SetWindowTextW(state->delimiterEdit, initial.c_str());

        mk(L"BUTTON", L";", BS_PUSHBUTTON, 14, 72, 42, 25, IDC_SEMI);
        mk(L"BUTTON", L"=", BS_PUSHBUTTON, 60, 72, 42, 25, IDC_EQUAL);
        mk(L"BUTTON", L":", BS_PUSHBUTTON, 106, 72, 42, 25, IDC_COLON);
        mk(L"BUTTON", L"|", BS_PUSHBUTTON, 152, 72, 42, 25, IDC_PIPE);
        mk(L"BUTTON", L",", BS_PUSHBUTTON, 198, 72, 42, 25, IDC_COMMA);
        mk(L"BUTTON", L"Tab", BS_PUSHBUTTON, 244, 72, 52, 25, IDC_TAB);
        mk(L"BUTTON", L"空白", BS_PUSHBUTTON, 300, 72, 62, 25, IDC_WHITESPACE);
        mk(L"BUTTON", L"空格", BS_PUSHBUTTON, 366, 72, 68, 25, IDC_SPACE);

        mk(L"STATIC", L"空格：连续 1+ 个 Space；空白：连续 1+ 个 Space/Tab，整段算 1 个界定符。", 0,
           14, 103, 446, 20, 0);

        int occurrenceY = 134;
        int exampleY = 166;
        int buttonsY = 202;
        if (state->showOutputFill) {
            mk(L"STATIC", L"输出填充（仅空白 \\s 对齐）：", 0, 14, 132, 190, 22, 0);
            state->outputFillCombo = mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL,
                                        206, 128, 150, 120, IDC_OUTPUT_FILL);
            SendMessageW(state->outputFillCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"空格"));
            SendMessageW(state->outputFillCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Tab"));
            SendMessageW(state->outputFillCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Tab + 空格"));
            SendMessageW(state->outputFillCombo, CB_SETCURSEL,
                         static_cast<WPARAM>(state->result.outputFill), 0);
            mk(L"STATIC", L"Tab 输出会使用当前 Notepad++ 的 Tab 宽度。", 0,
               14, 157, 360, 20, 0);
            occurrenceY = 188;
            exampleY = 220;
            buttonsY = 256;
        }

        mk(L"STATIC", L"从第", 0, 14, occurrenceY, 42, 22, 0);
        state->startEdit = mk(L"EDIT", L"", WS_BORDER | ES_NUMBER | ES_AUTOHSCROLL,
                              56, occurrenceY - 4, 55, 25, IDC_START);
        mk(L"STATIC", L"个界定符开始对齐", 0, 118, occurrenceY, 132, 22, 0);
        setUnsigned(state->startEdit, std::max<std::size_t>(1, state->result.startOccurrence));

        mk(L"STATIC", L"对齐数量", 0, 264, occurrenceY, 64, 22, 0);
        state->countEdit = mk(L"EDIT", L"", WS_BORDER | ES_NUMBER | ES_AUTOHSCROLL,
                              330, occurrenceY - 4, 48, 25, IDC_COUNT);
        mk(L"STATIC", L"（0 = 后面全部）", 0, 382, occurrenceY, 96, 22, 0);
        setUnsigned(state->countEdit, state->result.occurrenceCount);

        mk(L"STATIC", L"例：界定符 ';'，起始=3，数量=0 → 从第 3 个 ';' 开始一直对齐到最后。", 0,
           14, exampleY, 438, 22, 0);

        mk(L"BUTTON", L"确定", BS_DEFPUSHBUTTON, 276, buttonsY, 76, 29, IDC_OK_BUTTON);
        mk(L"BUTTON", L"取消", BS_PUSHBUTTON, 360, buttonsY, 76, 29, IDC_CANCEL_BUTTON);
        SetFocus(state->delimiterEdit);
        return 0;
    }
    case WM_COMMAND: {
        const int id = LOWORD(wParam);
        if (!state) break;
        switch (id) {
        case IDC_SEMI: setEdit(state->delimiterEdit, L";"); return 0;
        case IDC_EQUAL: setEdit(state->delimiterEdit, L"="); return 0;
        case IDC_COLON: setEdit(state->delimiterEdit, L":"); return 0;
        case IDC_PIPE: setEdit(state->delimiterEdit, L"|"); return 0;
        case IDC_COMMA: setEdit(state->delimiterEdit, L","); return 0;
        case IDC_TAB: setEdit(state->delimiterEdit, L"\\t"); return 0;
        case IDC_WHITESPACE: setEdit(state->delimiterEdit, L"\\s"); return 0;
        case IDC_SPACE: setEdit(state->delimiterEdit, L" "); return 0;
        case IDC_OK_BUTTON: {
            wchar_t buf[256]{};
            GetWindowTextW(state->delimiterEdit, buf, 255);
            state->result.delimiter = wideToUtf8(buf);

            std::size_t start = 0;
            std::size_t count = 0;
            if (!readUnsigned(state->startEdit, start) || start < 1) {
                MessageBoxW(hwnd, L"起始界定符序号必须是大于等于 1 的整数。",
                            L"NppAlign", MB_OK | MB_ICONINFORMATION);
                SetFocus(state->startEdit);
                return 0;
            }
            if (!readUnsigned(state->countEdit, count)) {
                MessageBoxW(hwnd, L"对齐数量必须是整数；0 表示从起始位置一直对齐到最后。",
                            L"NppAlign", MB_OK | MB_ICONINFORMATION);
                SetFocus(state->countEdit);
                return 0;
            }
            state->result.startOccurrence = start;
            state->result.occurrenceCount = count;
            if (state->showOutputFill && state->outputFillCombo) {
                const LRESULT selected = SendMessageW(state->outputFillCombo, CB_GETCURSEL, 0, 0);
                if (selected >= 0 && selected <= 2) {
                    state->result.outputFill = static_cast<nppalign::OutputFillMode>(selected);
                }
            }

            const auto decoded = nppalign::decodeDelimiter(state->result.delimiter);
            if (!nppalign::isWhitespaceRunDelimiter(state->result.delimiter) && decoded.empty()) {
                MessageBoxW(hwnd, L"请输入界定符。", L"NppAlign", MB_OK | MB_ICONINFORMATION);
                SetFocus(state->delimiterEdit);
                return 0;
            }
            if (decoded == "\n") {
                MessageBoxW(hwnd, L"换行符不能作为本插件的列界定符。", L"NppAlign",
                            MB_OK | MB_ICONINFORMATION);
                return 0;
            }

            state->result.accepted = true;
            DestroyWindow(hwnd);
            return 0;
        }
        case IDC_CANCEL_BUTTON:
            DestroyWindow(hwnd);
            return 0;
        default:
            break;
        }
        break;
    }
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace

DialogResult showDelimiterDialog(HWND owner,
                                 const wchar_t* title,
                                 const std::string& initialDelimiter,
                                 std::size_t initialStartOccurrence,
                                 std::size_t initialOccurrenceCount,
                                 nppalign::OutputFillMode initialOutputFill,
                                 bool showOutputFill) {
    static bool registered = false;
    static const wchar_t* kClass = L"NppAlignDelimiterDialog";
    if (!registered) {
        WNDCLASSW wc{};
        wc.lpfnWndProc = WndProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
        wc.lpszClassName = kClass;
        if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return {};
        registered = true;
    }

    State state;
    state.result.delimiter = initialDelimiter.empty() ? ";" : initialDelimiter;
    state.result.startOccurrence = std::max<std::size_t>(1, initialStartOccurrence);
    state.result.occurrenceCount = initialOccurrenceCount;
    state.result.outputFill = initialOutputFill;
    state.showOutputFill = showOutputFill;

    RECT ownerRc{};
    GetWindowRect(owner, &ownerRc);
    const int w = 470;
    const int h = showOutputFill ? 340 : 280;
    const int x = ownerRc.left + ((ownerRc.right - ownerRc.left) - w) / 2;
    const int y = ownerRc.top + ((ownerRc.bottom - ownerRc.top) - h) / 2;

    HWND hwnd = CreateWindowExW(WS_EX_DLGMODALFRAME, kClass, title,
                                WS_POPUP | WS_CAPTION | WS_SYSMENU,
                                x, y, w, h, owner, nullptr, GetModuleHandleW(nullptr), &state);
    if (!hwnd) return {};

    EnableWindow(owner, FALSE);
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    MSG msg{};
    while (IsWindow(hwnd) && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    EnableWindow(owner, TRUE);
    SetForegroundWindow(owner);
    return state.result;
}
