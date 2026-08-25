#include "NppPluginApi.h"
#include "AlignCore.h"
#include "Dialog.h"

#include <string>

namespace {
constexpr wchar_t PLUGIN_NAME[] = L"NppAlign";
constexpr int COMMAND_COUNT = 3;
FuncItem g_items[COMMAND_COUNT];
NppData g_npp;
std::string g_lastDelimiter = ";";
std::size_t g_lastStartOccurrence = 1;
std::size_t g_lastOccurrenceCount = 0;
nppalign::OutputFillMode g_lastOutputFill = nppalign::OutputFillMode::Spaces;

HWND currentScintilla() {
    int which = -1;
    SendMessageW(g_npp._nppHandle, NPPM_GETCURRENTSCINTILLA, 0, reinterpret_cast<LPARAM>(&which));
    if (which == 0) return g_npp._scintillaMainHandle;
    if (which == 1) return g_npp._scintillaSecondHandle;
    return nullptr;
}

bool getSelection(HWND sci, std::string& text, LRESULT& start, LRESULT& end) {
    start = SendMessageW(sci, SCI_GETSELECTIONSTART, 0, 0);
    end = SendMessageW(sci, SCI_GETSELECTIONEND, 0, 0);
    if (end <= start) return false;
    const auto lenWithNull = SendMessageW(sci, SCI_GETSELTEXT, 0, 0);
    if (lenWithNull <= 1) return false;
    std::string buf(static_cast<std::size_t>(lenWithNull), '\0');
    SendMessageW(sci, SCI_GETSELTEXT, 0, reinterpret_cast<LPARAM>(buf.data()));
    // SCI_GETSELTEXT returns the byte count including its terminating NUL.
    // Keep embedded NUL bytes in the selected data instead of truncating via strlen.
    buf.resize(static_cast<std::size_t>(lenWithNull - 1));
    text = std::move(buf);
    return true;
}

void replaceSelection(HWND sci, const std::string& text, LRESULT start, LRESULT end) {
    SendMessageW(sci, SCI_BEGINUNDOACTION, 0, 0);
    SendMessageW(sci, SCI_SETTARGETSTART, static_cast<WPARAM>(start), 0);
    SendMessageW(sci, SCI_SETTARGETEND, static_cast<WPARAM>(end), 0);
    // Counted replacement avoids C-string truncation if the selection contains NUL bytes.
    SendMessageW(sci, SCI_REPLACETARGET, static_cast<WPARAM>(text.size()),
                 reinterpret_cast<LPARAM>(text.data()));
    SendMessageW(sci, SCI_ENDUNDOACTION, 0, 0);
    SendMessageW(sci, SCI_SETSEL, start, start + static_cast<LRESULT>(text.size()));
}

void run(bool shrink) {
    HWND sci = currentScintilla();
    if (!sci) return;

    std::string selected;
    LRESULT start = 0, end = 0;
    if (!getSelection(sci, selected, start, end)) {
        MessageBoxW(g_npp._nppHandle,
                    L"请先选中需要处理的文本。\n\n"
                    L"NppAlign 不自动猜测处理范围，未保存的临时标签页也可以直接使用。",
                    PLUGIN_NAME, MB_OK | MB_ICONINFORMATION);
        return;
    }

    auto dlg = showDelimiterDialog(g_npp._nppHandle,
                                   shrink ? L"NppAlign - 压缩符号" : L"NppAlign - 对齐符号",
                                   g_lastDelimiter,
                                   g_lastStartOccurrence,
                                   g_lastOccurrenceCount,
                                   g_lastOutputFill,
                                   !shrink);
    if (!dlg.accepted) return;

    g_lastDelimiter = dlg.delimiter;
    g_lastStartOccurrence = dlg.startOccurrence;
    g_lastOccurrenceCount = dlg.occurrenceCount;
    if (!shrink) g_lastOutputFill = dlg.outputFill;

    nppalign::AlignOptions options;
    options.delimiter = dlg.delimiter;
    options.startOccurrence = dlg.startOccurrence;
    options.occurrenceCount = dlg.occurrenceCount;
    options.trimFields = true;
    options.outputFill = shrink ? g_lastOutputFill : dlg.outputFill;
    const LRESULT currentTabWidth = SendMessageW(sci, SCI_GETTABWIDTH, 0, 0);
    if (currentTabWidth > 0 && currentTabWidth <= 64) {
        options.tabWidth = static_cast<unsigned>(currentTabWidth);
    }

    const auto result = shrink ? nppalign::shrinkText(selected, options)
                               : nppalign::alignText(selected, options);
    if (result != selected) replaceSelection(sci, result, start, end);
}

void alignByDelimiter() { run(false); }
void shrinkByDelimiter() { run(true); }

void about() {
    MessageBoxW(g_npp._nppHandle,
                L"NppAlign v0.1.1-rc5\n\n"
                L"Notepad++ 临时文本界定符对齐插件。\n\n"
                L"原则：不猜格式、不解析语言、不要求保存文件。\n"
                L"选中文本 -> 指定界定符 -> 指定从第几个开始以及对齐数量 -> 对齐。\n\n"
                L"特殊输入：\n"
                L"  \\t  = Tab\n"
                L"  \\s  = 空白（连续 1 个或以上 Space / Tab，整段算一个符号）\n\n"
                L"空白 \\s 对齐可选择输出填充：空格、Tab、Tab + 空格。\n"
                L"Tab 模式使用当前 Notepad++ 文档的 Tab 宽度。",
                PLUGIN_NAME, MB_OK | MB_ICONINFORMATION);
}

void setCommand(int index, const wchar_t* name, PFUNCPLUGINCMD fn) {
    if (index < 0 || index >= COMMAND_COUNT) return;
    wcsncpy_s(g_items[index]._itemName, name, _TRUNCATE);
    g_items[index]._pFunc = fn;
    g_items[index]._init2Check = false;
    g_items[index]._pShKey = nullptr;
}

} // namespace

BOOL APIENTRY DllMain(HMODULE, DWORD, LPVOID) { return TRUE; }

extern "C" __declspec(dllexport) void setInfo(NppData data) {
    g_npp = data;
    setCommand(0, L"对齐符号", alignByDelimiter);
    setCommand(1, L"压缩符号", shrinkByDelimiter);
    setCommand(2, L"关于 NppAlign", about);
}

extern "C" __declspec(dllexport) const wchar_t* getName() { return PLUGIN_NAME; }

extern "C" __declspec(dllexport) FuncItem* getFuncsArray(int* count) {
    *count = COMMAND_COUNT;
    return g_items;
}

extern "C" __declspec(dllexport) void beNotified(SCNotification*) {}
extern "C" __declspec(dllexport) LRESULT messageProc(UINT, WPARAM, LPARAM) { return TRUE; }
extern "C" __declspec(dllexport) BOOL isUnicode() { return TRUE; }
