// InvisibleCharacterCleaner - a minimal Notepad++ plugin.
// Cleans every invisible character out of the current document except ordinary
// spaces, tabs and line breaks, so pasted text (for example SQL that fails with
// ORA-00911) contains only what you can see.
//
// Build: run `make` (needs MinGW-w64; see README.md). `make test` runs the
// self-test of the cleaning rules on any platform.
// Install: copy to  <Notepad++>\plugins\InvisibleCharacterCleaner\InvisibleCharacterCleaner.dll  and restart.

#include <stdlib.h>
#include <string.h>

// ---- Cleaning rules (no Windows dependencies) ------------------------------
enum Kind { KEEP = 0, TO_SPACE = 1, REMOVE = 2, TO_NEWLINE = 3 };

static bool in(long cp, long lo, long hi) { return cp >= lo && cp <= hi; }

// What to do with one Unicode code point.
static Kind classify(long cp) {
    if (cp == '\t' || cp == '\n' || cp == '\r') return KEEP;
    if (cp < 0x20 || cp == 0x7F) return REMOVE;            // C0 controls, DEL
    if (cp < 0x80) return KEEP;                             // printable ASCII
    if (cp == 0x85) return TO_NEWLINE;                      // NEL
    if (cp < 0xA0) return REMOVE;                           // C1 controls
    if (cp == 0xA0) return TO_SPACE;                        // no-break space
    if (cp == 0xAD) return REMOVE;                          // soft hyphen
    if (cp == 0x34F || cp == 0x61C) return REMOVE;          // grapheme joiner, Arabic letter mark
    if (cp == 0x115F || cp == 0x1160) return REMOVE;        // Hangul fillers
    if (cp == 0x1680) return TO_SPACE;                      // Ogham space
    if (cp == 0x17B4 || cp == 0x17B5) return REMOVE;        // Khmer invisible vowels
    if (in(cp, 0x180B, 0x180F)) return REMOVE;              // Mongolian separators / selectors
    if (in(cp, 0x2000, 0x200A)) return TO_SPACE;            // en/em/thin/hair/figure spaces
    if (in(cp, 0x200B, 0x200F)) return REMOVE;              // zero-width space/joiners, LRM, RLM
    if (cp == 0x2028 || cp == 0x2029) return TO_NEWLINE;    // line / paragraph separator
    if (in(cp, 0x202A, 0x202E)) return REMOVE;              // bidi embeddings / overrides
    if (cp == 0x202F || cp == 0x205F) return TO_SPACE;      // narrow no-break, math space
    if (in(cp, 0x2060, 0x206F)) return REMOVE;              // word joiner, invisible operators, bidi isolates
    if (cp == 0x2800 || cp == 0x3000) return TO_SPACE;      // blank braille, ideographic space
    if (cp == 0x3164 || cp == 0xFFA0) return REMOVE;        // Hangul fillers
    if (in(cp, 0xFE00, 0xFE0F)) return REMOVE;              // variation selectors
    if (cp == 0xFEFF) return REMOVE;                        // zero-width no-break space / stray BOM
    if (in(cp, 0xFFF9, 0xFFFB)) return REMOVE;              // interlinear annotation controls
    if (in(cp, 0x1BCA0, 0x1BCA3)) return REMOVE;            // shorthand format controls
    if (in(cp, 0x1D173, 0x1D17A)) return REMOVE;            // musical format controls
    if (in(cp, 0xE0000, 0xE0FFF)) return REMOVE;            // tags, variation selectors supplement
    return KEEP;
}

// Single-byte (ANSI) documents: bytes 0x80-0x9F are printable in most Windows
// code pages (curly quotes, euro sign), so only the safe cases are touched.
static Kind classifyAnsi(unsigned char b) {
    if (b == '\t' || b == '\n' || b == '\r') return KEEP;
    if (b < 0x20 || b == 0x7F) return REMOVE;
    if (b == 0xA0) return TO_SPACE;
    if (b == 0xAD) return REMOVE;
    return KEEP;
}

// Decode one UTF-8 sequence. Returns its length; cp is -1 for invalid bytes.
static int decodeUtf8(const unsigned char *s, size_t n, long *cp) {
    unsigned char c = s[0];
    int len;
    long v;
    if (c < 0x80) { *cp = c; return 1; }
    else if (c >= 0xC2 && c <= 0xDF) { len = 2; v = c & 0x1F; }
    else if (c >= 0xE0 && c <= 0xEF) { len = 3; v = c & 0x0F; }
    else if (c >= 0xF0 && c <= 0xF4) { len = 4; v = c & 0x07; }
    else { *cp = -1; return 1; }
    if ((size_t)len > n) { *cp = -1; return 1; }
    for (int i = 1; i < len; ++i) {
        if ((s[i] & 0xC0) != 0x80) { *cp = -1; return 1; }
        v = (v << 6) | (s[i] & 0x3F);
    }
    *cp = v;
    return len;
}

struct Edit {
    size_t pos;
    int len;
    Kind kind;
};

struct EditList {
    Edit *items;
    size_t count;
    size_t capacity;
    size_t byKind[4];
};

static bool addEdit(EditList *list, size_t pos, int len, Kind kind) {
    if (list->count == list->capacity) {
        size_t cap = list->capacity ? list->capacity * 2 : 256;
        Edit *p = (Edit *)realloc(list->items, cap * sizeof(Edit));
        if (!p) return false;
        list->items = p;
        list->capacity = cap;
    }
    list->items[list->count].pos = pos;
    list->items[list->count].len = len;
    list->items[list->count].kind = kind;
    ++list->count;
    ++list->byKind[kind];
    return true;
}

// Find every character that needs cleaning. Returns false if out of memory.
static bool scan(const unsigned char *s, size_t n, bool utf8, EditList *list) {
    memset(list, 0, sizeof(*list));
    size_t i = 0;
    while (i < n) {
        int len = 1;
        Kind kind;
        if (utf8) {
            long cp;
            len = decodeUtf8(s + i, n - i, &cp);
            kind = cp < 0 ? KEEP : classify(cp);
        } else {
            kind = classifyAnsi(s[i]);
        }
        if (kind != KEEP && !addEdit(list, i, len, kind)) return false;
        i += len;
    }
    return true;
}

#ifdef ICC_TEST
// ---- Native self-test of the rules -----------------------------------------
#include <stdio.h>
#include <string>

static std::string clean(const std::string &in, bool utf8, const char *eol) {
    EditList list;
    scan((const unsigned char *)in.data(), in.size(), utf8, &list);
    std::string out = in;
    for (size_t k = list.count; k-- > 0;) {
        const Edit &e = list.items[k];
        const char *repl = e.kind == TO_SPACE ? " " : e.kind == TO_NEWLINE ? eol : "";
        out.replace(e.pos, e.len, repl);
    }
    free(list.items);
    return out;
}

static int failures = 0;
static void check(const char *name, const std::string &got, const std::string &want) {
    if (got != want) { ++failures; printf("FAIL %s\n", name); }
    else printf("ok   %s\n", name);
}

int main() {
    check("plain text untouched", clean("UPDATE t SET\r\n\ta = 'x';\n", true, "\n"), "UPDATE t SET\r\n\ta = 'x';\n");
    check("nbsp", clean("a\xC2\xA0" "b", true, "\n"), "a b");
    check("narrow nbsp, em space, ideographic", clean("a\xE2\x80\xAF" "b\xE2\x80\x83" "c\xE3\x80\x80" "d", true, "\n"), "a b c d");
    check("zero-width chars", clean("a\xE2\x80\x8B" "b\xE2\x80\x8D" "c\xEF\xBB\xBF" "d\xE2\x81\xA0" "e", true, "\n"), "abcde");
    check("bidi marks and overrides", clean("\xE2\x80\x8E" "a\xE2\x80\xAE" "b\xE2\x81\xA6", true, "\n"), "ab");
    check("soft hyphen", clean("co\xC2\xAD" "op", true, "\n"), "coop");
    check("control chars", clean(std::string("a\x00" "b\x07" "c\x0B" "d\x0C" "e\x1B" "f\x7F" "g", 13), true, "\n"), "abcdefg");
    check("C1 control", clean("a\xC2\x9F" "b", true, "\n"), "ab");
    check("unicode line separators", clean("a\xE2\x80\xA8" "b\xE2\x80\xA9" "c\xC2\x85" "d", true, "\r\n"), "a\r\nb\r\nc\r\nd");
    check("variation selector and tag", clean("x\xEF\xB8\x8F" "y\xF3\xA0\x80\x81" "z", true, "\n"), "xyz");
    check("visible non-ASCII kept", clean("caf\xC3\xA9 \xE2\x80\x99 \xE6\x97\xA5 \xF0\x9F\x98\x80", true, "\n"), "caf\xC3\xA9 \xE2\x80\x99 \xE6\x97\xA5 \xF0\x9F\x98\x80");
    check("invalid utf-8 left alone", clean("a\xA0" "b\xC2", true, "\n"), "a\xA0" "b\xC2");
    check("ansi nbsp and soft hyphen", clean("a\xA0" "b\xAD" "c\x01" "d", false, "\n"), "a bcd");
    check("ansi curly quotes kept", clean("\x93hi\x94 \x80", false, "\n"), "\x93hi\x94 \x80");
    printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures != 0;
}

#else
// ---- Notepad++ plugin ------------------------------------------------------
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include "version.h"
#define ICC_WIDEN2(x) L##x
#define ICC_WIDEN(x) ICC_WIDEN2(x)

// Plugin interface (from Notepad++'s PluginInterface.h)
struct NppData {
    HWND _nppHandle;
    HWND _scintillaMainHandle;
    HWND _scintillaSecondHandle;
};
typedef void(__cdecl *PFUNCPLUGINCMD)();
struct ShortcutKey {
    bool _isCtrl;
    bool _isAlt;
    bool _isShift;
    UCHAR _key;
};
const int menuItemSize = 64;
struct FuncItem {
    wchar_t _itemName[menuItemSize];
    PFUNCPLUGINCMD _pFunc;
    int _cmdID;
    bool _init2Check;
    ShortcutKey *_pShKey;
};

#define NPPMSG (WM_USER + 1000)
#define NPPM_GETCURRENTSCINTILLA (NPPMSG + 4)
#define NPPM_MENUCOMMAND (NPPMSG + 48)
#define IDM_FORMAT_TOUNIX 45002 // Edit > EOL Conversion > Unix (LF)

#define SCI_GETLENGTH 2006
#define SCI_GETEOLMODE 2030
#define SCI_BEGINUNDOACTION 2078
#define SCI_ENDUNDOACTION 2079
#define SCI_GETCODEPAGE 2137
#define SCI_GETREADONLY 2140
#define SCI_SETTARGETSTART 2190
#define SCI_SETTARGETEND 2192
#define SCI_REPLACETARGET 2194
#define SCI_GETCHARACTERPOINTER 2520
#define SC_CP_UTF8 65001

static const wchar_t PLUGIN_NAME[] = L"Invisible Character Cleaner";
static NppData nppData;

static HWND currentScintilla() {
    int which = 0;
    SendMessage(nppData._nppHandle, NPPM_GETCURRENTSCINTILLA, 0, (LPARAM)&which);
    return which == 0 ? nppData._scintillaMainHandle : nppData._scintillaSecondHandle;
}

struct CleanResult {
    bool ok;
    size_t toSpace, removed, toNewline;
};

static CleanResult cleanDocument(HWND sci) {
    CleanResult r = {false, 0, 0, 0};
    if (SendMessage(sci, SCI_GETREADONLY, 0, 0)) {
        MessageBox(nppData._nppHandle, L"This document is read-only.", PLUGIN_NAME, MB_OK | MB_ICONWARNING);
        return r;
    }
    const LRESULT codePage = SendMessage(sci, SCI_GETCODEPAGE, 0, 0);
    if (codePage != SC_CP_UTF8 && codePage != 0) {
        MessageBox(nppData._nppHandle,
                   L"This document uses a double-byte encoding.\n"
                   L"Convert it to UTF-8 first (Encoding > Convert to UTF-8), then run this again.",
                   PLUGIN_NAME, MB_OK | MB_ICONWARNING);
        return r;
    }
    const size_t length = (size_t)SendMessage(sci, SCI_GETLENGTH, 0, 0);
    const unsigned char *text = (const unsigned char *)SendMessage(sci, SCI_GETCHARACTERPOINTER, 0, 0);
    EditList list;
    if (!text || !scan(text, length, codePage == SC_CP_UTF8, &list)) {
        MessageBox(nppData._nppHandle, L"Not enough memory to clean this document.", PLUGIN_NAME, MB_OK | MB_ICONERROR);
        return r;
    }
    const LRESULT eolMode = SendMessage(sci, SCI_GETEOLMODE, 0, 0);
    const char *eol = eolMode == 0 ? "\r\n" : eolMode == 1 ? "\r" : "\n";

    // Apply from the end backwards so earlier positions stay valid.
    SendMessage(sci, SCI_BEGINUNDOACTION, 0, 0);
    for (size_t k = list.count; k-- > 0;) {
        const Edit &e = list.items[k];
        const char *repl = e.kind == TO_SPACE ? " " : e.kind == TO_NEWLINE ? eol : "";
        SendMessage(sci, SCI_SETTARGETSTART, (WPARAM)e.pos, 0);
        SendMessage(sci, SCI_SETTARGETEND, (WPARAM)(e.pos + e.len), 0);
        SendMessage(sci, SCI_REPLACETARGET, (WPARAM)lstrlenA(repl), (LPARAM)repl);
    }
    SendMessage(sci, SCI_ENDUNDOACTION, 0, 0);

    r.ok = true;
    r.toSpace = list.byKind[TO_SPACE];
    r.removed = list.byKind[REMOVE];
    r.toNewline = list.byKind[TO_NEWLINE];
    free(list.items);
    return r;
}

static void report(const CleanResult &r, bool eolConverted) {
    if (!r.ok) return;
    wchar_t msg[400];
    if (r.toSpace + r.removed + r.toNewline == 0)
        lstrcpyW(msg, L"No invisible characters found.");
    else
        wsprintf(msg,
                 L"Converted %u invisible space(s) to ordinary spaces.\n"
                 L"Removed %u zero-width / control character(s).\n"
                 L"Converted %u Unicode line separator(s) to line breaks.",
                 (unsigned)r.toSpace, (unsigned)r.removed, (unsigned)r.toNewline);
    if (eolConverted) lstrcatW(msg, L"\n\nLine endings converted to LF.");
    MessageBox(nppData._nppHandle, msg, PLUGIN_NAME, MB_OK | MB_ICONINFORMATION);
}

static void convertEolToLf() {
    // Use Notepad++'s own command so its status bar and buffer state stay in sync.
    SendMessage(nppData._nppHandle, NPPM_MENUCOMMAND, 0, IDM_FORMAT_TOUNIX);
}

static void __cdecl cmdClean() { report(cleanDocument(currentScintilla()), false); }
static void __cdecl cmdEolToLf() { convertEolToLf(); }
static void __cdecl cmdCleanBoth() {
    CleanResult r = cleanDocument(currentScintilla());
    if (!r.ok) return;
    convertEolToLf();
    report(r, true);
}
static void __cdecl cmdAbout() {
    MessageBox(nppData._nppHandle,
               L"Invisible Character Cleaner " ICC_WIDEN(ICC_VERSION_STR) L"\n\n"
               L"Cleans every invisible character except ordinary spaces, tabs and line breaks:\n\n"
               L"  \x2022 No-break and other Unicode spaces become ordinary spaces.\n"
               L"  \x2022 Zero-width characters, soft hyphens, direction marks, variation\n"
               L"     selectors and control characters are removed.\n"
               L"  \x2022 Unicode line separators become normal line breaks.\n\n"
               L"Each command works on the whole current document and can be undone with Ctrl+Z.",
               PLUGIN_NAME, MB_OK | MB_ICONINFORMATION);
}

static const int nbFunc = 5;
static FuncItem funcItems[nbFunc];

static void setCommand(int i, const wchar_t *name, PFUNCPLUGINCMD fn) {
    lstrcpynW(funcItems[i]._itemName, name, menuItemSize);
    funcItems[i]._pFunc = fn;
    funcItems[i]._cmdID = 0;
    funcItems[i]._init2Check = false;
    funcItems[i]._pShKey = NULL;
}

extern "C" {

__declspec(dllexport) void setInfo(NppData data) {
    nppData = data;
    setCommand(0, L"Clean invisible characters", cmdClean);
    setCommand(1, L"Convert line endings to LF", cmdEolToLf);
    setCommand(2, L"Clean both (invisible characters + line endings)", cmdCleanBoth);
    setCommand(3, L"", NULL); // separator
    setCommand(4, L"About", cmdAbout);
}

__declspec(dllexport) const wchar_t *getName() { return PLUGIN_NAME; }

__declspec(dllexport) FuncItem *getFuncsArray(int *count) {
    *count = nbFunc;
    return funcItems;
}

__declspec(dllexport) void beNotified(void * /*SCNotification*/) {}

__declspec(dllexport) LRESULT messageProc(UINT, WPARAM, LPARAM) { return TRUE; }

__declspec(dllexport) BOOL isUnicode() { return TRUE; }

} // extern "C"

BOOL APIENTRY DllMain(HANDLE, DWORD, LPVOID) { return TRUE; }
#endif // ICC_TEST
