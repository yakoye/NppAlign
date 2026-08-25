#pragma once

#ifdef _WIN32
#include <windows.h>
#else
#error NppAlign plugin is Windows-only.
#endif

struct SCNotification;

struct NppData {
    HWND _nppHandle = nullptr;
    HWND _scintillaMainHandle = nullptr;
    HWND _scintillaSecondHandle = nullptr;
};

using PFUNCPLUGINCMD = void (__cdecl*)();

struct ShortcutKey {
    bool _isCtrl = false;
    bool _isAlt = false;
    bool _isShift = false;
    UCHAR _key = 0;
};

constexpr int menuItemSize = 64;
struct FuncItem {
    wchar_t _itemName[menuItemSize] = { L'\0' };
    PFUNCPLUGINCMD _pFunc = nullptr;
    int _cmdID = 0;
    bool _init2Check = false;
    ShortcutKey* _pShKey = nullptr;
};

// Notepad++ plugin messages used by this plugin.
constexpr UINT NPPMSG = WM_USER + 1000;
constexpr UINT NPPM_GETCURRENTSCINTILLA = NPPMSG + 4;

// Scintilla messages used by this plugin.
constexpr UINT SCI_BEGINUNDOACTION = 2078;
constexpr UINT SCI_ENDUNDOACTION = 2079;
constexpr UINT SCI_GETTABWIDTH = 2121;
constexpr UINT SCI_GETSELECTIONSTART = 2143;
constexpr UINT SCI_GETSELECTIONEND = 2145;
constexpr UINT SCI_SETSEL = 2160;
constexpr UINT SCI_GETSELTEXT = 2161;
constexpr UINT SCI_REPLACESEL = 2170;
constexpr UINT SCI_SETTARGETSTART = 2190;
constexpr UINT SCI_SETTARGETEND = 2192;
constexpr UINT SCI_REPLACETARGET = 2194;
