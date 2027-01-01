// tankmod.dll - Insaniquarium / 怪怪水族箱  Virtual-Tank PAGING + EXPAND MOD
// ============================================================================
// 1) Fish Setup screen gets << >> page buttons; clicking rebuilds the screen
//    showing the next/previous 20 virtual-tank fish, without quitting.
// 2) Virtual tank capacity raised from 20 to 100 (so you can actually BUY
//    more fish instead of "Fishtank is Full").
//
// Reverse-engineered addresses (Chinese exe, imagebase 0x400000):
//   0x48F9A8 : cmp ecx,0x13 / ja  -- "mVirtualTankId < 20" filter in ctor
//   0x48FA22 : cmp [ebp+8],0x14 / jge -- "i < 20" button loop limit
//   0x48FA46 : mov ecx,[ebp+8]; push eax; push ecx -- CreateFishButton call prep
//   0x48EFB0 : SimFishScreen constructor (this=screen, [ebp+8]=WinFishApp*)
//   0x48EFDB : ctor+0x2B, 5 bytes "mov esi,ecx; mov [ebp-0x74],esi" (hook spot)
//   0x4B5A10 : WinFishApp::SwitchToSimFishScreen (thiscall, ecx=WinFishApp*)
//   0x49F4A0 : Board::GetNextVirtualTankId  (thiscall, ecx=Board*, returns int)
//   0x49F540 :   ... mov eax,[eax+0xC4]  (reads mVirtualTankId during scan)
//   0x49F57C :   ... or eax,-1           ("no free slot" branch -> return -1)
//   0x482EB0 : SimFishScreen draw routine (called every frame while on screen)
//   screen+0xA4 = WinFishApp*
// ============================================================================
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <wchar.h>
#pragma comment(lib, "msimg32.lib")     // TransparentBlt for the pill plates

// ING: the pager is drawn into the game's own framebuffer (MemoryImage +
// BltRotated, same pipeline as GiftBox v8 / ModMenu v7.9) so OBS game capture
// records it.  GDI+ only loads the sprite PNGs.
#include <gdiplus.h>
using namespace Gdiplus;
#pragma comment(lib, "gdiplus.lib")

static char g_modDir[MAX_PATH] = { 0 };

// the Fish Setup pager now uses the game's OWN button art -- the same
// DialogButton2.gif purple pill (3 states) the help screen's Previous/Next
// buttons are made of, embedded as 24-bit DIBs keyed to RGB(1,0,0)
#include "storebtn_dib.h"

static char g_logpath[MAX_PATH];
static void LOG(const char* fmt, ...) {
    char buf[1024];
    va_list ap; va_start(ap, fmt);
    vsnprintf_s(buf, sizeof(buf), _TRUNCATE, fmt, ap); va_end(ap);
    HANDLE f = CreateFileA(g_logpath, GENERIC_WRITE, FILE_SHARE_READ, NULL,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f != INVALID_HANDLE_VALUE) {
        SetFilePointer(f, 0, NULL, FILE_END);
        DWORD w; WriteFile(f, buf, (DWORD)strlen(buf), &w, NULL); CloseHandle(f);
    }
}

// ---------------- shared state ----------------
static DWORD g_base = 0, g_delta = 0;

// ---------------- build profile ------------------------------------------
// The Chinese build (2009) and the English retail/Steam build (2007) are two
// separate compilations of the same source: the code is shaped the same but
// every address differs, and most object offsets are 0x18 lower.  Everything
// that is version-specific lives in the table below, picked at load time by
// looking at the bytes on disk.  One DLL then serves both builds.
struct GameProfile {
    DWORD filter, filterResume, filterJa;   // "vtId < 20" gate in the ctor pass
    DWORD pagelim, to28, to52;              // "i < 20" button loop + its targets
    DWORD btnid, to4b;                      // CreateFishButton call prep
    DWORD ctor, ctorResume;                 // SimFishScreen ctor + hook spot
    DWORD entry, entryResume;               // GetNextVirtualTankId entry
    DWORD ids, idsResume;                   // ...its mVirtualTankId read
    DWORD res;                              // ...its return-value path
    DWORD draw, drawResume;                 // per-frame screen draw
    DWORD rebuild;                          // WinFishApp::SwitchToSimFishScreen
};
static GameProfile A;
static int g_en = 0;                        // 1 = English (retail / Steam body)
static int OFF_VTID = 0xC4;                 // GameObject::mVirtualTankId

static const GameProfile PROF_CN = {
    0x48F9A8, 0x48F9AD, 0x48F9D5,
    0x48FA22, 0x48FA28, 0x48FA52,
    0x48FA46, 0x48FA4B,
    0x48EFDB, 0x48EFE0,
    0x49F4A0, 0x49F4A6,
    0x49F540, 0x49F546,
    0x49F582,
    0x482EB0, 0x482EB5,
    0x4B5A10
};
static const GameProfile PROF_EN = {
    0x52F9D8, 0x52F9DD, 0x52FA02,
    0x52FA47, 0x52FA4D, 0x52FA78,
    0x52FA6C, 0x52FA71,
    0x52F2EB, 0x52F2F0,
    0x53A890, 0x53A896,
    0x53A921, 0x53A927,
    0x53A961,
    0x528DD0, 0x528DD5,
    0x54C060
};

static void PickProfile();

static int   g_page = 0;              // 0-based
static DWORD g_pageStart = 0;         // g_page * 20, latched when a ctor runs
static DWORD g_app = 0;               // WinFishApp*
static DWORD g_boardLive = 0;         // Board* captured from Board::Draw this (ecx)
static DWORD g_lastBoard = 0;         // detects "entered a new tank"
static DWORD g_screen = 0;            // current SimFishScreen*
static HWND  g_gameHwnd = 0;
static HWND  g_btnHwnd = 0;
static WNDPROC g_oldProc = 0;
static volatile LONG g_init = 0;
static volatile LONG g_seenCtor = 0;
static volatile DWORD g_ctorAt = 0;      // tick of the last Fish Setup ctor
static volatile LONG g_drawCount = 0; // incremented every frame by the draw hook
static volatile LONG g_maxSeen = 0;   // max(mVirtualTankId)+1 seen during a slot scan
static volatile LONG g_scanCount = 0;  // number of slot scans performed
static volatile LONG g_btnShown = 0;
static DWORD g_cont = 0;              // board's object-set container (see FilterHook)
static DWORD g_contOff = 0;           // g_cont - mBoard, stable across rebuilds

#define TANK_MAX 100                  // usable virtual-tank ids: 0..99
#define PAGE_CAP 5                    // hard cap: TANK_MAX / 20 fish per page
// Total page count is configurable in mods\BetterVirtualTank\mod.ini:
//   [Pager]
//   Pages=5          ; total page count, 1..PAGE_CAP (5 pages = 100 fish)
// Loaded once in DllMain (see LoadConfig).
static int g_maxPage = PAGE_CAP;

#define ADP(va) ((DWORD)((va) + g_delta))
#define WM_PAGE (WM_APP + 0x71)
#define TIMER_FIX 0xC0DE
#define HK_NEXT 1
#define HK_PREV 2

// ---- fullscreen API, owned by the mod loader (wsock32.dll) -----------------
// The whole fullscreen takeover (windowed forcing, mode-change vetoes, the
// mod's own F11 fullscreen, desktop restore) moved into the loader on
// 2026-11-21 so it works with ANY mod combination.  tankmod only asks the
// loader for the current state and delegates toggles; it never changes the
// display mode itself.
typedef int  (__stdcall *PFN_IQGET)(void);
typedef void (__stdcall *PFN_IQTOG)(void);
typedef BOOL (__stdcall *PFN_IQCLAMP)(HWND, int, int, BOOL, int*, int*, int*, int*);
static PFN_IQGET   pIQGetFull = NULL;
static PFN_IQTOG   pIQTog     = NULL;
static PFN_IQCLAMP pIQClamp   = NULL;

static void BindFsApi(void) {
    HMODULE h = GetModuleHandleA("wsock32.dll");
    if (!h) { LOG("fs api: wsock32.dll not loaded\n"); return; }
    pIQGetFull = (PFN_IQGET)GetProcAddress(h, "IQModGetFullscreen");
    pIQTog     = (PFN_IQTOG)GetProcAddress(h, "IQModToggleFullscreen");
    pIQClamp   = (PFN_IQCLAMP)GetProcAddress(h, "IQModClampWindow");
    LOG("fs api: get=%d tog=%d clamp=%d\n",
        !!pIQGetFull, !!pIQTog, !!pIQClamp);
}
// 1 while the loader's own fullscreen is active (F11 / Alt+Enter / options).
static int FsFull(void) { return pIQGetFull ? pIQGetFull() : 0; }

static void InitOnce();
static void FrameRestore();
static BOOL CALLBACK EnumCb(HWND h, LPARAM lp);
static void IngOnDraw(void* gfx);   // ING pager draw (defined below)

// Picked once, right after the base address is known (see InstallHooks).
static void PickProfile() {
    const BYTE* cn = (const BYTE*)ADP(0x48F9A8);
    const BYTE* en = (const BYTE*)ADP(0x52F9D8);
    if (cn[0] == 0x83 && cn[1] == 0xF9 && cn[2] == 0x13 && cn[3] == 0x77) {
        A = PROF_CN; g_en = 0; OFF_VTID = 0xC4;
        LOG("profile: Chinese build\n");
    } else if (en[0] == 0x83 && en[1] == 0xF9 && en[2] == 0x13 && en[3] == 0x77) {
        A = PROF_EN; g_en = 1; OFF_VTID = 0xAC;
        LOG("profile: English build (retail / Steam)\n");
    } else {
        A = PROF_CN;                       // best effort; the per-patch byte
                                           // checks below will refuse to patch
        LOG("profile: UNKNOWN build\n");
    }
}

// mods\BetterVirtualTank\mod.ini -> [Pager] Pages = total page count (1..5)
static void LoadConfig(void) {
    char ini[MAX_PATH];
    if (g_modDir[0]) strcpy_s(ini, MAX_PATH, g_modDir);
    else strcpy_s(ini, MAX_PATH, "mods\\");
    strcat_s(ini, MAX_PATH, "mod.ini");
    int v = GetPrivateProfileIntA("Pager", "Pages", PAGE_CAP, ini);
    if (v < 1) v = 1;
    if (v > PAGE_CAP) v = PAGE_CAP;
    g_maxPage = v;
    LOG("config: [Pager] Pages=%d (%s)\n", g_maxPage, ini);
}

// Is the game (or the strip itself) the foreground app right now?
static BOOL GameIsForeground(void) {
    HWND fg = GetForegroundWindow();
    if (!fg) return FALSE;
    DWORD pid = 0; GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}

// Two separate problems, two separate fixes:
//  * HWND_TOP never clears WS_EX_TOPMOST, so once the strip had been topmost it
//    stayed above every application forever -> clear the bit explicitly first;
//  * passing another window as hWndInsertAfter puts this window BEHIND it
//    ("precede" in the Z order), which hid the strip underneath the game ->
//    move to HWND_TOP of the non-topmost group instead.
static void DropStripTopmost(void) {
    if (!g_btnHwnd) return;
    // Only touch it when the bit is actually set; doing it twice a second
    // unconditionally re-shuffles the z-order and makes the strip flicker.
    if (!(GetWindowLongW(g_btnHwnd, GWL_EXSTYLE) & WS_EX_TOPMOST)) return;
    SetWindowPos(g_btnHwnd, HWND_NOTOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

// The strip is an OWNED window of the game window.  That single property gives
// everything that was being faked before: an owned window always sits directly
// above its owner (so the game can never paint over it), it is clipped away when
// the owner is covered by another application, and it disappears with the owner
// when minimised.  No WS_EX_TOPMOST and no "hide because the game lost focus".
static void ApplyStripZOrder(void) {
    if (!g_btnHwnd) return;
    if (GetWindowLongW(g_btnHwnd, GWL_EXSTYLE) & WS_EX_TOPMOST)
        SetWindowPos(g_btnHwnd, HWND_NOTOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

static void MoveOverlay(void) {
    if (!g_btnHwnd || !g_gameHwnd) return;
    // The strip spans the bottom band of the game's client area: the pager
    // pills sit in the two bottom corners, the page label in the middle (all
    // drawn in-game; this window only catches the clicks).  Positioned from
    // client space so title-bar / border sizes can never shift it.
    RECT cr; GetClientRect(g_gameHwnd, &cr);
    int cw = cr.right - cr.left, ch = cr.bottom - cr.top;
    if (cw < 200 || ch < 200) return;
    POINT pt = { 0, 0 };
    ClientToScreen(g_gameHwnd, &pt);
    int h = 44;
    SetWindowPos(g_btnHwnd, NULL, pt.x, pt.y + ch - h, cw, h,
                 SWP_NOZORDER | SWP_NOACTIVATE);
}


// ================= fish-name rescue =================
// The Chinese build saves mName correctly but never restores it on load, so a
// renamed fish loses its name after leaving / re-entering the tank.  We read the
// name table straight out of the newest sim*.dat and push the missing names back
// into the live GameObject objects while the Fish Setup screen is being built.
//
// GameObject layout (recovered from the live memory scan, not guessed):
//   +0xC4  mVirtualTankId  (long)
//   +0xCC  mName           (std::wstring, MSVC 24 bytes)
//            +0xCC  16-byte inline buffer  (8 wchar = 7 chars + NUL) | heap ptr
//            +0xDC  size  (in wchar)
//            +0xE0  reserved/capacity (== 7 marks the SSO case)
//   +0xE8  mTimeBought     (8 bytes, matches "mov [eax+0xE8]" @0x48F9B9)
//
// Proof: a fish renamed to "abc" showed CC=00620061 D0=00000063 DC=00000003
// E0=00000007 -- UTF-16 'a','b','c' plus size 3 and the SSO marker 7 that every
// object carries.  The old +0xC8 guess read float garbage (0x41000000 = 8.0f),
// which is why the previous attempt never wrote anything.
// The save file is NOT a usable name source: this build drops names on load and
// then writes the empty value straight back into sim1.dat, so a name survives
// exactly one session and is gone forever.  Proven on disk: the 21:31 backup had
// vtId=0 -> "ONE", the file written at 21:57 had 20 records and 0 names.
//
// So the mod keeps its own slot -> name table next to the exe (fish_names.txt)
// and treats *that* as the authority:
//   - any name it sees in memory is captured and written to the file at once
//   - any empty name in memory is restored from the file
// This makes names survive restarts even though the game wipes its own save.
#define MAXNAMES 512
#define NAMELEN  64

struct NameEntry { int id; wchar_t name[NAMELEN]; };
static NameEntry g_db[MAXNAMES];
static int  g_dbCount = 0;
static char g_dbPath[MAX_PATH] = { 0 };
// Folder holding this mod.dll (e.g. <game>\mods\BetterVirtualTank\).  Set once
// in DllMain from our own HMODULE so every mod keeps its data next to itself,
// independent of where the exe is or what the folder is named.
static volatile LONG g_fixCount = 0;
static volatile LONG g_diagCount = 0;
static volatile LONG g_badCapture = 0, g_badShape = 0;
static volatile LONG g_writes = 0;        // actual name writes (not diagnostics)
static DWORD g_lastFix = 0;
static LONG  g_lastDrawSeen = -1;
static int   g_fixRebuilds = 0;
static volatile LONG g_frameN = 0;

// Capture debounce.  A name is only adopted after it looked identical on
// several consecutive visits to the *same* object, so half-built objects,
// recycled heap and transient defaults can never poison the table.
static int     g_capRun[TANK_MAX];
static wchar_t g_capLast[TANK_MAX][NAMELEN];

// live GameObject pointers captured by the filter hook (main thread only)
#define MAXOBJ 96
static DWORD g_objs[MAXOBJ];
static int   g_objVt[MAXOBJ];           // slot id seen when captured (staleness check)
static int   g_objCount = 0;
static volatile LONG g_scanDumps = 0;

static BOOL MemReadable(const void* p, SIZE_T len);

// remember every real virtual-tank fish so later scans can revisit them
static void __cdecl CollectObj(DWORD obj, int vtId) {
    if (!obj || (DWORD)obj < 0x10000) return;
    if (vtId < 0 || vtId >= TANK_MAX) return;
    if (g_objCount >= MAXOBJ) return;
    for (int i = 0; i < g_objCount; i++) if (g_objs[i] == obj) return;
    g_objs[g_objCount] = obj;
    g_objVt[g_objCount] = vtId;
    g_objCount++;
}

// A fish sold / tank reset frees its object; the cached pointer would then point
// at recycled heap.  Only touch it while it still looks like a live game object.
static BOOL ObjAlive(DWORD o, int vt) {
    if (!o || o < 0x10000) return FALSE;
    if (!MemReadable((void*)o, 0xEC)) return FALSE;
    if (*(int*)(o + 0xC4) != vt) return FALSE;            // slot reassigned
    DWORD vptr = *(DWORD*)o;                              // vtable lives in the exe
    if (vptr < g_base + 0x80000) return FALSE;
    if (vptr >= g_base + 0x400000) return FALSE;
    return TRUE;
}

static void ScanAsciiObj(DWORD obj, int vtId) {
    if (!obj || (DWORD)obj < 0x10000) return;
    if (!MemReadable((void*)obj, 0x180)) { LOG("  vtId=%d unreadable\n", vtId); return; }
    BYTE* p = (BYTE*)obj;
    for (int off = 0; off < 0x180; ) {
        int j = off;
        while (j < 0x180 && p[j] >= 0x20 && p[j] < 0x7F) j++;
        int len = j - off;
        if (len >= 3) {
            char tmp[56]; int n = len > 48 ? 48 : len;
            memcpy(tmp, p + off, n); tmp[n] = 0;
            LOG("  vtId=%2d +%03X '%s'\n", vtId, off, tmp);
            off = j;
        } else off++;
    }
}

static void ScanTick(void) {
    if (!g_objCount) return;
    if (InterlockedIncrement(&g_scanDumps) > 10) return;
    LOG("--- ascii scan #%d (%d objs) ---\n", (int)g_scanDumps, g_objCount);
    int lim = g_objCount < 24 ? g_objCount : 24;
    for (int i = 0; i < lim; i++) {
        DWORD o = g_objs[i];
        if (!o || (DWORD)o < 0x10000) continue;
        int vt = *(int*)(o + 0xC4);
        BYTE* p = (BYTE*)o;
        LOG("obj[%02d] %08X vt=%2d | C8=%08X CC=%08X D0=%08X D4=%08X D8=%08X DC=%d E0=%d\n",
            i, o, vt,
            *(DWORD*)(p + 0xC8), *(DWORD*)(p + 0xCC), *(DWORD*)(p + 0xD0),
            *(DWORD*)(p + 0xD4), *(DWORD*)(p + 0xD8),
            (int)*(DWORD*)(p + 0xDC), (int)*(DWORD*)(p + 0xE0));
        {
            DWORD wsz = *(DWORD*)(p + 0xDC), wres = *(DWORD*)(p + 0xE0);
            if (wsz <= 16 && (wres == 7 || MemReadable(*(void**)(p + 0xCC), 34))) {
                const wchar_t* src = (wres == 7) ? (const wchar_t*)(p + 0xCC)
                                                 : *(const wchar_t**)(p + 0xCC);
                wchar_t tmp[24]; ZeroMemory(tmp, sizeof(tmp));
                memcpy(tmp, src, wsz * 2);
                char a[80] = { 0 };
                WideCharToMultiByte(CP_ACP, 0, tmp, -1, a, 80, NULL, NULL);
                LOG("   wide name = '%s' (%d wchar, res=%d)\n", a, (int)wsz, (int)wres);
            }
        }
        ScanAsciiObj(o, vt);
    }
    LOG("--- ascii scan end ---\n");
}

// ---------------- name database (fish_names.txt next to this mod.dll) ------
static void DbPathGet() {
    if (g_dbPath[0]) return;
    // g_modDir was set in DllMain from our own module handle.  Fall back to the
    // old game-folder\mods path if for some reason it was not initialised.
    if (!g_modDir[0]) {
        GetModuleFileNameA(NULL, g_modDir, MAX_PATH);
        char* s = strrchr(g_modDir, '\\');
        if (s) *(s + 1) = 0;
        strcat_s(g_modDir, MAX_PATH, "mods\\");
    }
    strcpy_s(g_dbPath, MAX_PATH, g_modDir);
    strcat_s(g_dbPath, MAX_PATH, "fish_names.txt");
    CreateDirectoryA(g_modDir, NULL);          // be safe
}

static int DbFind(int id) {
    for (int i = 0; i < g_dbCount; i++) if (g_db[i].id == id) return i;
    return -1;
}

static void DbSave() {
    DbPathGet();
    HANDLE f = CreateFileA(g_dbPath, GENERIC_WRITE, FILE_SHARE_READ, NULL,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) { LOG("NameDB: save failed err=%lu\n", GetLastError()); return; }
    const char* hdr = "# tankmod fish names: slot|name  (UTF-8). Safe to edit by hand.\r\n";
    DWORD w = 0;
    WriteFile(f, hdr, (DWORD)strlen(hdr), &w, NULL);
    for (int i = 0; i < g_dbCount; i++) {
        char nm[NAMELEN * 4] = { 0 };
        char line[NAMELEN * 4 + 16];
        WideCharToMultiByte(CP_UTF8, 0, g_db[i].name, -1, nm, sizeof(nm) - 1, NULL, NULL);
        int n = wsprintfA(line, "%d|%s\r\n", g_db[i].id, nm);
        WriteFile(f, line, (DWORD)n, &w, NULL);
    }
    CloseHandle(f);
}

static void DbLoad() {
    DbPathGet();
    g_dbCount = 0;
    HANDLE f = CreateFileA(g_dbPath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) { LOG("NameDB: no file yet (%s)\n", g_dbPath); return; }
    DWORD size = GetFileSize(f, NULL), got = 0;
    if (!size || size > 256 * 1024) { CloseHandle(f); return; }
    char* buf = (char*)HeapAlloc(GetProcessHeap(), 0, size + 1);
    if (!buf) { CloseHandle(f); return; }
    ReadFile(f, buf, size, &got, NULL);
    CloseHandle(f);
    buf[got] = 0;

    char* p = buf;
    while (*p && g_dbCount < MAXNAMES) {
        char* e = p; while (*e && *e != '\n') e++;
        char line[400];
        int ln = (int)(e - p);
        if (ln > 0 && ln < (int)sizeof(line)) {
            memcpy(line, p, ln); line[ln] = 0;
            if (line[ln - 1] == '\r') line[ln - 1] = 0;
            if (line[0] != '#' && line[0]) {
                char* bar = strchr(line, '|');
                if (bar) {
                    *bar = 0;
                    int id = atoi(line);
                    if (bar[1] && id >= 0 && id < TANK_MAX) {
                        ZeroMemory(g_db[g_dbCount].name, sizeof(g_db[g_dbCount].name));
                        int nw = MultiByteToWideChar(CP_UTF8, 0, bar + 1, -1,
                                            g_db[g_dbCount].name, NAMELEN - 1);
                        // Trim trailing control chars (e.g. a stray 0x01 left by a
                        // previous corrupted save) so names never show as "ONE?".
                        if (nw > 0) {
                            while (nw > 0 && g_db[g_dbCount].name[nw - 1] < 0x20) {
                                g_db[g_dbCount].name[--nw] = 0;
                            }
                        }
                        if (g_db[g_dbCount].name[0]) {
                            g_db[g_dbCount].id = id;
                            g_dbCount++;
                        }
                    }
                }
            }
        }
        p = (*e) ? e + 1 : e;
    }
    HeapFree(GetProcessHeap(), 0, buf);
    LOG("NameDB: loaded %d names (%s)\n", g_dbCount, g_dbPath);
}

static void DbSet(int id, const wchar_t* w) {
    if (id < 0 || id >= TANK_MAX || !w || !w[0]) return;
    int i = DbFind(id);
    if (i >= 0) {
        if (wcscmp(g_db[i].name, w) == 0) return;       // unchanged -> no disk churn
        wcsncpy_s(g_db[i].name, NAMELEN, w, NAMELEN - 1);
    } else {
        if (g_dbCount >= MAXNAMES) return;
        g_db[g_dbCount].id = id;
        wcsncpy_s(g_db[g_dbCount].name, NAMELEN, w, NAMELEN - 1);
        g_dbCount++;
    }
    char a[160] = { 0 };
    WideCharToMultiByte(CP_ACP, 0, w, -1, a, 160, NULL, NULL);
    LOG("NameDB: captured vtId=%d '%s'\n", id, a);
    DbSave();
}

// Names can still be sitting in old save files / our own backups.  Read every
// sim*.* in userdata (newest first) and adopt any slot we do not know yet.
static void SeedFromSaves() {
    // DISABLED 2026-11-20: this scanned every sim*.* under the SHARED
    // ProgramData folder -- including stale backups -- and injected their
    // slot->name pairs into whatever save happened to be open.  In a fresh
    // save the tank is empty, so those ghost names were then written into
    // freshly-constructed fish objects by SyncName, corrupting them and
    // crashing the game the moment the first fish was bought.
    // Name persistence is fully handled by our own fish_names.txt (DbLoad /
    // DbSet / DbSave) -- this binary save scraping was always a fragile
    // guess and is no longer needed.  Kept here, disabled, for reference.
    return;
    // Merge, do not replace.  This used to run only when the table was empty,
    // which meant a single captured name permanently blocked the save files
    // from being read again - so every fish named in a later session stayed
    // nameless.  Now every screen build re-scans and only fills the slots the
    // table does not know yet (the in-memory capture always wins).
    static DWORD lastScan = 0;
    DWORD now = GetTickCount();
    if (lastScan && (DWORD)(now - lastScan) < 2000) return;   // paging rebuilds
    lastScan = now;
    char pattern[MAX_PATH];
    DWORD n = GetEnvironmentVariableA("PROGRAMDATA", pattern, MAX_PATH);
    if (!n || n >= MAX_PATH - 96) strcpy_s(pattern, "C:\\ProgramData");
    strcat_s(pattern, "\\PopCap Games\\Insaniquarium\\userdata\\sim*.*");

    WIN32_FIND_DATAA fd;
    HANDLE hf = FindFirstFileA(pattern, &fd);
    if (hf == INVALID_HANDLE_VALUE) { LOG("Seed: no save files\n"); return; }
    char dir[MAX_PATH];
    strcpy_s(dir, pattern);
    char* sl = strrchr(dir, '\\'); if (sl) *(sl + 1) = 0;

    char paths[40][MAX_PATH];
    FILETIME times[40];
    int cnt = 0;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        if (cnt >= 40) break;
        strcpy_s(paths[cnt], dir);
        strcat_s(paths[cnt], fd.cFileName);
        times[cnt] = fd.ftLastWriteTime;
        cnt++;
    } while (FindNextFileA(hf, &fd));
    FindClose(hf);

    for (int a = 0; a < cnt; a++)
        for (int b = a + 1; b < cnt; b++)
            if (CompareFileTime(&times[b], &times[a]) > 0) {
                FILETIME t = times[a]; times[a] = times[b]; times[b] = t;
                char tmp[MAX_PATH];
                strcpy_s(tmp, paths[a]); strcpy_s(paths[a], paths[b]); strcpy_s(paths[b], tmp);
            }

    static const BYTE sig[8] = { 0x50,0,0,0, 0x50,0,0,0 };
    int recovered = 0;
    for (int k = 0; k < cnt; k++) {
        HANDLE f = CreateFileA(paths[k], GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (f == INVALID_HANDLE_VALUE) continue;
        DWORD size = GetFileSize(f, NULL), got = 0;
        if (!size || size > 8 * 1024 * 1024) { CloseHandle(f); continue; }
        BYTE* buf = (BYTE*)HeapAlloc(GetProcessHeap(), 0, size);
        if (!buf) { CloseHandle(f); continue; }
        ReadFile(f, buf, size, &got, NULL);
        CloseHandle(f);

        for (DWORD i = 0; i + 0x20 < got && g_dbCount < MAXNAMES; i++) {
            if (memcmp(buf + i, sig, 8) != 0) continue;
            int id = *(int*)(buf + i + 0x0C);
            int nl = *(unsigned short*)(buf + i + 0x10);
            if (id < 0 || id >= TANK_MAX) { i += 7; continue; }
            if (nl <= 0 || nl >= NAMELEN || i + 0x12 + (DWORD)nl > got) { i += 7; continue; }
            if (DbFind(id) >= 0) { i += 7; continue; }     // newest file already won
            wchar_t w[NAMELEN];
            ZeroMemory(w, sizeof(w));
            int wl = MultiByteToWideChar(CP_ACP, 0, (const char*)(buf + i + 0x12), nl,
                                         w, NAMELEN - 1);
            if (wl > 0) {
                g_db[g_dbCount].id = id;
                wcsncpy_s(g_db[g_dbCount].name, NAMELEN, w, NAMELEN - 1);
                g_dbCount++; recovered++;
            }
            i += 7;
        }
        HeapFree(GetProcessHeap(), 0, buf);
    }
    LOG("Seed: recovered %d names from old saves\n", recovered);
    if (recovered) DbSave();
}

static BOOL MemReadable(const void* p, SIZE_T len) {
    if (!p || (DWORD)p < 0x10000) return FALSE;
    MEMORY_BASIC_INFORMATION mi;
    if (VirtualQuery(p, &mi, sizeof(mi)) != sizeof(mi)) return FALSE;
    if (mi.State != MEM_COMMIT) return FALSE;
    if (mi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return FALSE;
    DWORD end = (DWORD)p + (DWORD)len;
    DWORD regEnd = (DWORD)mi.BaseAddress + (DWORD)mi.RegionSize;
    return end <= regEnd;
}

// GameObject::DrawName returns early when board+0x528 is clear, so the name is
// never painted even though it is stored.  The Chinese build drops that byte on
// load, so nail it down from the draw path itself (the 800 ms timer also does
// this, but the very first frames would otherwise draw blank labels).
static int g_flagFixes = 0;
static void __cdecl EnsureNameFlag(DWORD obj) {
    if (!obj || obj < 0x10000) return;
    const DWORD oApp   = g_en ? 0x88  : 0xA0;    // GameObject::mApp
    const DWORD oBoard = g_en ? 0x730 : 0x830;   // WinFishApp::mBoard
    const DWORD oFlag  = g_en ? 0x4FC : 0x528;   // Board::mShowFishNames
    if (!MemReadable((void*)(obj + oApp), 4)) return;
    DWORD app = *(DWORD*)(obj + oApp);
    if (!app || app < 0x10000) return;
    // On a cold start no Fish Setup ctor has run yet, so g_app is still 0.
    // Every live GameObject carries the app pointer - latch it here.
    if (!g_app) g_app = app;
    if (!MemReadable((void*)(app + oBoard), 4)) return;
    DWORD board = *(DWORD*)(app + oBoard);
    if (!board || board < 0x10000) return;
    if (!MemReadable((void*)(board + oFlag), 1)) return;
    if (*(BYTE*)(board + oFlag) == 0) {
        *(BYTE*)(board + oFlag) = 1;
        if (g_flagFixes < 3) {
            g_flagFixes++;
            LOG("tank: names flag was off -> forced on (draw path)\n");
        }
    }
}

#define NAME_OFF 0xCC    // wstring body (inline buffer or heap pointer)
#define NAME_SZ  0xDC    // size in wchar
#define NAME_RES 0xE0    // 7 => short-string optimisation (inline)

// Called from the filter hook / timer / draw hook with the live GameObject*.
// allowCapture=false is used on the per-frame path to keep it allocation-free
// (restore only).  Returns TRUE only when it actually wrote a name.
static BOOL __cdecl SyncName(DWORD obj, int vtId, BOOL allowCapture) {
    // The name system is the ChineseInput mod's job, and every offset it needs
    // (mName, mApp, ...) is Chinese-build specific.  On the English build this
    // mod never touches names -- it exists for paging and capacity only.
    if (g_en) return FALSE;
    if (!obj || obj < 0x10000) return FALSE;
    if (vtId < 0 || vtId >= TANK_MAX) return FALSE;
    if (!MemReadable((void*)obj, NAME_RES + 4)) return FALSE;

    SIZE_T sz  = *(SIZE_T*)(obj + NAME_SZ);
    SIZE_T res = *(SIZE_T*)(obj + NAME_RES);
    WORD   w0  = *(WORD*)(obj + NAME_OFF);

    if (InterlockedIncrement(&g_diagCount) <= 30)
        LOG("diag vtId=%2d obj=%08X sz=%-3d res=%-5d w0=%04X\n",
            vtId, obj, (int)sz, (int)res, (unsigned)w0);

    // Every call site of SyncName is guaranteed to be a real GameObject (the
    // DrawName entry, the DrawFish entry, or the game's own fish-set walk), so
    // it is safe to repair the member in place.  The Chinese loader never
    // constructs mName, so it can hold pure garbage: capacity 0, random size,
    // junk buffer.  Normalise it to the default empty SSO string first - that
    // is exactly what the missing constructor would have produced.
    BOOL shapeOK = ((res == 7) || (res > 7 && res <= 512)) && sz <= 512;
    if (!shapeOK) {
        // 2026-11-20: never rebuild mName by force here.  ZeroMemory(obj+0xCC,
        // 0x10) writes 16 bytes into whatever object the hook happened to be
        // handed -- a fish that is still being constructed (buying the first
        // fish), or a non-fish widget, gets corrupted and the game dies
        // silently.  A genuine, fully-built GameObject always has a sane
        // wstring shape (res==7 / 7<res<=512), so skipping the odd shape costs
        // nothing and removes the memory corruption.
        if (g_badShape < 8) {
            g_badShape++;
            LOG("mName skip (bad shape) vtId=%d sz=%d res=%d\n", vtId, (int)sz, (int)res);
        }
        return FALSE;
    }

    if (sz > 0) {                               // has a name: capture it
        // res==0 means +0xC8 is NOT a constructed wstring (garbage size/buffer).
        // Reading it as a heap pointer produces junk and corrupts the name DB.
        // Also require a sane heap capacity for the non-SSO case.
        BOOL shapeOK = (res == 7) || (res > 7 && res <= 512);
        if (allowCapture && shapeOK && sz <= NAMELEN - 1) {
            const wchar_t* src = (res == 7) ? (const wchar_t*)(obj + NAME_OFF)
                                            : *(const wchar_t**)(obj + NAME_OFF);
            if (MemReadable(src, (sz + 1) * 2)) {
                wchar_t tmp[NAMELEN];
                ZeroMemory(tmp, sizeof(tmp));
                memcpy(tmp, src, sz * 2);
                // Reject control chars / garbage: a real name is printable text.
                BOOL printable = TRUE;
                for (SIZE_T i = 0; i < sz; i++)
                    if (tmp[i] < 0x20 || tmp[i] == 0xFFFD || tmp[i] > 0xFFEF) {
                        printable = FALSE; break;
                    }
                if (printable) {
                    // Debounce: adopt only a name that looks the same on
                    // several consecutive visits.  The first sighting just
                    // seeds the candidate, so a one-frame artefact never
                    // reaches the table.
                    if (wcscmp(g_capLast[vtId], tmp) == 0) {
                        if (g_capRun[vtId] < 1000) g_capRun[vtId]++;
                    } else {
                        wcsncpy_s(g_capLast[vtId], NAMELEN, tmp, NAMELEN - 1);
                        g_capRun[vtId] = 1;
                    }
                    if (g_capRun[vtId] >= 3) DbSet(vtId, tmp);
                } else if (g_badCapture < 8) {
                    g_badCapture++;
                    LOG("capture rejected vtId=%d sz=%d res=%d (garbage wstring)\n",
                        vtId, (int)sz, (int)res);
                }
            }
        }
        return FALSE;
    }

    int di = DbFind(vtId);                      // empty: restore from our table
    if (di < 0) return FALSE;
    const wchar_t* want = g_db[di].name;
    if (!want[0]) return FALSE;

    int wlen = (int)wcslen(want);
    if (wlen > NAMELEN - 1) wlen = NAMELEN - 1;

    // res==0 => +0xC8 is not a constructed wstring.  These objects are often
    // widgets/other types that merely happen to have +0xC4==0.  Writing them
    // corrupts the object (crash at 0x5353F2 on reopen) -- never touch.
    if (res != 7 && !(res > 7 && res <= 512)) {
        if (g_badShape < 8) {
            g_badShape++;
            LOG("NameRestore vtId=%d skip: res=%d (not a wstring)\n", vtId, (int)res);
        }
        return FALSE;
    }

    if (res == 7) {                             // inline buffer: 7 wchar max
        if (wlen > 7) wlen = 7;
        memcpy((void*)(obj + NAME_OFF), want, wlen * 2);
        *(WORD*)(obj + NAME_OFF + wlen * 2) = 0;
        *(SIZE_T*)(obj + NAME_SZ) = (SIZE_T)wlen;
    } else if (res > 7) {                        // heap buffer: reuse, never realloc
        wchar_t* p = *(wchar_t**)(obj + NAME_OFF);
        if (!MemReadable(p, (wlen + 1) * 2)) return FALSE;
        if ((SIZE_T)wlen > res) return FALSE;
        memcpy(p, want, wlen * 2);
        p[wlen] = 0;
        *(SIZE_T*)(obj + NAME_SZ) = (SIZE_T)wlen;
    } else {
        LOG("NameRestore vtId=%d skip: res=%d\n", vtId, (int)res);
        return FALSE;
    }

    // Only "real" repairs (ctor pass / timer) may trigger a screen refresh; the
    // per-frame keep-alive writes must not, or we would rebuild forever.
    if (allowCapture) InterlockedIncrement(&g_writes);
    LONG k = InterlockedIncrement(&g_fixCount);
    if (k <= 60) {
        char a[160] = { 0 };
        WideCharToMultiByte(CP_ACP, 0, want, -1, a, 160, NULL, NULL);
        LOG("NameRestore vtId=%d <- '%s' (%d wchar, fix #%d)\n", vtId, a, wlen, (int)k);
    }
    return TRUE;
}

// ================= filter hook (0x48F9A8) =================
static DWORD g_f_resume = 0, g_f_ja = 0;

// Accept virtual-tank ids 0..99.  Ids >= 100 are the "+100 shadow" copies of
// real fish and 1000+ are pets; id < 0 means a live board object (not a slot).
// This is the same shape as the original "cmp ecx,0x13 / ja" test, just wider.
// eax still holds the GameObject* here, so we also rescue its lost name.
//
// REGISTER DISCIPLINE (this used to crash at 0x48F9AD):
//   0x48F9A8  cmp ecx,0x13 / ja        <- replaced by this jump
//   0x48F9AD  mov ecx,[eax+0xE8]       <- needs EAX = GameObject*, EBX = 0
// The helper calls are cdecl and destroy EAX/ECX/EDX, so every register the
// gated code still uses must be saved in a plain push/pop pair.  An earlier
// version did "pushad ... pushad, pushad ... popad", which leaked 32 bytes of
// stack per fish and restored EAX from the wrong frame -> EAX=0 -> crash.
__declspec(naked) static void FilterHook() {
    __asm {
        push ebx
        push esi
        push edi
        mov  esi, eax                     ; esi = GameObject*
        mov  edi, ecx                     ; edi = vtId
        mov  eax, dword ptr [ebp + 8]     ; object-set container (board + 0x11C)
        mov  dword ptr [g_cont], eax      ; remembered for the tank-side keeper
        ; 2026-11-20 SPLIT: name system moved to the standalone ChineseInput
        ; mod.  CollectObj/SyncName calls removed so this mod never touches
        ; fish_names.txt or the live mName.  Register/stack shape unchanged.
        mov  eax, esi
        mov  ecx, edi
        pop  edi
        pop  esi
        pop  ebx
        cmp  ecx, 100
        ja   FSKIP
        jmp  dword ptr [g_f_resume]       ; 0x48F9AD (in range -> insert)
    FSKIP:
        jmp  dword ptr [g_f_ja]           ; 0x48F9D5 (out of range -> skip)
    }
}

// Stage B1: page window at button-creation time: keep [pageStart, pageStart+20)
static DWORD g_to52 = 0, g_to28 = 0, g_to4b = 0;

__declspec(naked) static void PageLimitHook() {
    __asm {
        push eax                             ; 0x48FA28 expects eax = iterator node
        mov eax, dword ptr [ebp + 8]         ; running object index
        sub eax, dword ptr [g_pageStart]
        cmp eax, 20
        jae PGSKIP                           ; unsigned: covers both <0 and >=20
        pop eax                              ; pop does not touch flags
        jmp dword ptr [g_to28]               ; build this button
    PGSKIP:
        pop eax
        jmp dword ptr [g_to52]               ; skip button, keep looping
    }
}

__declspec(naked) static void ButtonIdHook() {
    __asm {
        mov ecx, dword ptr [ebp + 8]        ; replay: mov ecx,[ebp+8]
        sub ecx, dword ptr [g_pageStart]    ; buttonId = index - pageStart
        push eax                             ; replay: push eax (object)
        push ecx                             ; replay: push ecx (button id)
        jmp dword ptr [g_to4b]               ; 0x48FA4B (mov ecx,esi)
    }
}

// English build: the same loop, but the index is loaded into EDX and the
// object pointer (ECX) is pushed first -- 8B 55 08 51 52 at 0x52FA6C.
__declspec(naked) static void ButtonIdHookEN() {
    __asm {
        mov edx, dword ptr [ebp + 8]        ; replay: mov edx,[ebp+8]
        sub edx, dword ptr [g_pageStart]
        push ecx                             ; replay: push ecx (object)
        push edx                             ; replay: push edx (button id)
        jmp dword ptr [g_to4b]               ; 0x52FA71 (mov ecx,esi)
    }
}

// ================= ctor hook (0x48EFDB) =================
static DWORD g_c_resume = 0;
static void OnCtor(DWORD app, DWORD screen) {
    g_app = app; g_screen = screen;
    g_pageStart = (DWORD)(g_page * 20);
    g_objCount = 0;                          // refill from the filter pass that follows
    g_fixRebuilds = 0;                       // new screen -> allow refreshes again
    g_lastDrawSeen = -1;
    InterlockedExchange(&g_seenCtor, 1);
    InterlockedExchange((volatile LONG*)&g_ctorAt, GetTickCount());
    InterlockedIncrement(&g_drawCount);      // treat as alive right now
    // instant show: the ctor runs on the game thread exactly when the Fish
    // Setup screen is built -- no reason to wait for the next watch poll
    if (g_btnHwnd && !g_btnShown) {
        InterlockedExchange(&g_btnShown, 1);
        ShowWindow(g_btnHwnd, SW_SHOWNOACTIVATE);
        LOG("btn: instant show from ctor\n");
    }
    LOG("OnCtor app=%08X screen=%08X page=%d pageStart=%d\n",
        app, screen, g_page, g_pageStart);
    // 2026-11-20 SPLIT: name table now owned by the standalone ChineseInput
    // mod.  DbLoad/SeedFromSaves removed here.
    if (!g_init) { InterlockedExchange(&g_init, 1); InitOnce(); }
    if (g_btnHwnd) InvalidateRect(g_btnHwnd, NULL, TRUE);
}
__declspec(naked) static void CtorHook() {
    __asm {
        pushad
        push ecx                     ; 2nd arg: this (screen)
        push dword ptr [ebp + 8]     ; 1st arg: theApp (cdecl, right-to-left)
        call OnCtor
        add esp, 8
        popad
        ; replay original 5 bytes: mov esi,ecx ; mov [ebp-0x74],esi
        mov esi, ecx
        mov dword ptr [ebp - 0x74], esi
        jmp dword ptr [g_c_resume]
    }
}

// English build: identical, but the frame is 0x18 bytes smaller, so the
// spilled screenshot pointer lives at [ebp-0x58] (8B F1 89 75 A8).
__declspec(naked) static void CtorHookEN() {
    __asm {
        pushad
        push ecx
        push dword ptr [ebp + 8]
        call OnCtor
        add esp, 8
        popad
        mov esi, ecx
        mov dword ptr [ebp - 0x58], esi
        jmp dword ptr [g_c_resume]
    }
}

// ================= ING: pager drawn into the game framebuffer ================
// Same pipeline as GiftBox v8 / ModMenu v7.9: build static game MemoryImages
// once (never rewritten afterwards - DDImage::BltRotated purges the pixel
// buffer after the first draw) and Blt them from the Fish Setup screen's own
// per-frame draw, which this DLL already hooks.  OBS game capture records it.
//   CN: MemoryImage ctor base+0x1584E0, vtable base+0x299E3C
//   EN: MemoryImage ctor base+0x5DA10,  vtable base+0x1B13B4
// The TankPageBtn window stays only as an invisible click-catcher over the two
// corner pill zones (colour-key + alpha 1), so clicks keep working while the
// picture itself lives inside the game surface.

typedef unsigned int u32;
#define ING_IMG_SIZE       0x70
#define ING_IMG_W_OFF      0x24
#define ING_IMG_H_OFF      0x28
#define ING_IMG_BITS_OFF   0x38
#define ING_GFX_IMAGE_OFF  0x04
#define ING_GFX_CLIP_OFF   0x20
#define ING_GFX_MODE_OFF   0x44
#define ING_SLOT_BLT       11
#define ING_SLOT_BITS      25
#define ING_SLOT_CREATE    30
#define ING_SLOT_GETBITS   31
#define ING_SLOT_SETMODE   32

typedef void (__thiscall *IngCtorFn)(void*, void*);
typedef void (__thiscall *IngCreateFn)(void*, int, int);
typedef void* (__thiscall *IngGetBitsFn)(void*);
typedef void (__thiscall *IngSetModeFn)(void*, int, int);
typedef void (__thiscall *IngVoidFn)(void*);
struct IngRect  { int x, y, w, h; };
struct IngColor { int r, g, b, a; };      // Sexy::Color = four ints
typedef void (__thiscall *IngBltFn)(void*, void*, float, float,
                                    const IngRect*, const IngRect*,
                                    const IngColor*, int, double, float, float);

static volatile BOOL g_ingOk = FALSE, g_ingTried = FALSE;
static BOOL g_ingLogOnce = FALSE;

// pager layout on the 640x480 surface (client coordinates); the pills sit in
// the two bottom corners, the page label centred just above the bottom edge
static int g_prevW = 69, g_prevH = 17;    // per-pill size (from the sprite)
static int g_nextW = 69, g_nextH = 17;

static void* g_ingPrev = 0;               // MemoryImage: prev pill
static void* g_ingPrevH = 0;              // hover state (glow plate)
static void* g_ingPrevP = 0;              // pressed state
static void* g_ingNext = 0;               // MemoryImage: next pill
static void* g_ingNextH = 0;
static void* g_ingNextP = 0;
static void* g_ingLbl[PAGE_CAP];          // one page label image per page
static int   g_ingLblW[PAGE_CAP], g_ingLblH[PAGE_CAP];
static unsigned char* g_pillPrevBgra = 0;
static unsigned char* g_pillNextBgra = 0;

// hover / press state lives here so both the overlay window and the in-game
// drawing can read it (moved up from the strip section below)
static int g_hoverBtn = 0;     // -1 prev / +1 next / 0 none
static int g_pressBtn = 0;     // -1 / +1 while left button is held

static u32 Rd32(u32 a) { return *(volatile u32*)(uintptr_t)a; }

static BOOL IngReadable(const void* p, size_t n) {
    uintptr_t a = (uintptr_t)p, end = a + n;
    if (!a || end < a) return FALSE;
    while (a < end) {
        MEMORY_BASIC_INFORMATION mbi;
        if (!VirtualQuery((const void*)a, &mbi, sizeof(mbi))) return FALSE;
        if (mbi.State != MEM_COMMIT) return FALSE;
        if (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return FALSE;
        a = (uintptr_t)mbi.BaseAddress + mbi.RegionSize;
    }
    return TRUE;
}

static ULONG_PTR g_gdipToken = 0;
static BOOL GdipInitMod(void) {
    if (g_gdipToken) return TRUE;
    GdiplusStartupInput in;
    in.GdiplusVersion = 1; in.DebugEventCallback = NULL;
    in.SuppressBackgroundThread = FALSE; in.SuppressExternalCodecs = FALSE;
    return GdiplusStartup(&g_gdipToken, &in, NULL) == Ok;
}
static unsigned char* LoadPngBgraMod(const char* path, int* outW, int* outH) {
    *outW = *outH = 0;
    if (!GdipInitMod()) return NULL;
    WCHAR wpath[MAX_PATH * 2];
    if (!MultiByteToWideChar(CP_ACP, 0, path, -1, wpath, MAX_PATH * 2)) return NULL;
    Bitmap bmp(wpath, FALSE);
    if (bmp.GetLastStatus() != Ok) return NULL;
    const UINT w = bmp.GetWidth(), h = bmp.GetHeight();
    unsigned char* out = NULL;
    if (w && h && w <= 512 && h <= 512) {
        Rect r(0, 0, (INT)w, (INT)h);
        BitmapData bd;
        if (bmp.LockBits(&r, ImageLockModeRead, PixelFormat32bppARGB, &bd) == Ok) {
            out = (unsigned char*)malloc((size_t)w * h * 4);
            if (out) for (UINT y = 0; y < h; y++)
                memcpy(out + (size_t)y * w * 4,
                       (const unsigned char*)bd.Scan0 + (INT_PTR)y * bd.Stride, (size_t)w * 4);
            bmp.UnlockBits(&bd);
        }
    }
    if (out) { *outW = (int)w; *outH = (int)h; }
    return out;
}

// sprites\pageprev.png / pagenext.png inside this mod's folder (the game's own
// pill art, lifted from a screenshot); a missing file falls back to the
// built-in DialogButton2 plate below.
static unsigned char* LoadPillArt(const char* name, int* w, int* h) {
    char path[MAX_PATH * 2];
    unsigned char* p = NULL;
    if (g_modDir[0]) {
        sprintf(path, "%ssprites\\%s", g_modDir, name);
        p = LoadPngBgraMod(path, w, h);
        if (p) LOG("ING: sprite %s from file %dx%d\n", name, *w, *h);
    }
    return p;
}

// built-in fallback: 24bpp bottom-up DIB keyed to RGB(1,0,0) -> BGRA
static unsigned char* PlateToBgra(const unsigned char* dib, int w, int h) {
    const BITMAPINFOHEADER* bh = (const BITMAPINFOHEADER*)dib;
    if (!dib || bh->biBitCount != 24 || bh->biHeight != h || (int)bh->biWidth != w)
        return NULL;
    int stride = ((w * 3) + 3) & ~3;
    unsigned char* out = (unsigned char*)calloc((size_t)w * h, 4);
    if (!out) return NULL;
    for (int y = 0; y < h; y++) {
        const unsigned char* src = dib + 40 + (h - 1 - y) * stride;
        unsigned char* dst = out + (size_t)y * w * 4;
        for (int x = 0; x < w; x++) {
            const unsigned char* sp = src + x * 3;   // B,G,R
            unsigned char* dp = dst + x * 4;
            dp[0] = sp[0]; dp[1] = sp[1]; dp[2] = sp[2];
            dp[3] = (sp[0] == 0 && sp[1] == 0 && sp[2] == 1) ? 0 : 255;
        }
    }
    return out;
}

// "第 X / N 页" (CN) or "Page X / N" (EN): white glyphs with a black outline.
// Two GDI passes into a top-down 32bpp DIB give the coverage maps (glyph on
// black, outline on white); alpha is the max of the two.  One static image per
// page, built once at init, never rewritten afterwards.
static unsigned char* RenderPageLabel(int page, int* outW, int* outH) {
    *outW = *outH = 0;
    wchar_t txt[48];
    if (g_en) wsprintfW(txt, L"Page %d / %d", page + 1, g_maxPage);
    else      wsprintfW(txt, L"第 %d / %d 页", page + 1, g_maxPage);
    HDC sdc = GetDC(NULL);
    HDC mdc = CreateCompatibleDC(sdc);
    HFONT f = CreateFontA(-13, 0, 0, 0, FW_BOLD, 0, 0, 0,
        g_en ? ANSI_CHARSET : DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0,
        g_en ? "Tahoma" : "Microsoft YaHei");
    HGDIOBJ of = SelectObject(mdc, f);
    RECT rc = { 0, 0, 220, 40 };
    DrawTextW(mdc, txt, -1, &rc, DT_CALCRECT | DT_NOPREFIX);
    int w = rc.right - rc.left + 6, h = rc.bottom - rc.top + 6;
    if (w < 8) w = 8;
    if (w > 220) w = 220;
    if (h < 8) h = 8;
    if (h > 48) h = 48;
    BITMAPINFO bi; ZeroMemory(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = NULL;
    HBITMAP hb = CreateDIBSection(sdc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    unsigned char* out = NULL;
    if (hb && bits) {
        HGDIOBJ ob = SelectObject(mdc, hb);
        RECT fill = { 0, 0, w, h };
        RECT tr = { 3, 3, w - 3, h - 3 };
        // pass 1: outline coverage (black text on white)
        HBRUSH wb = CreateSolidBrush(RGB(255, 255, 255));
        FillRect(mdc, &fill, wb); DeleteObject(wb);
        SetBkMode(mdc, TRANSPARENT);
        SetTextColor(mdc, RGB(0, 0, 0));
        RECT t2;
        for (int k = 0; k < 4; k++) {
            t2 = tr;
            if (k == 0) OffsetRect(&t2, -1, 0);
            if (k == 1) OffsetRect(&t2, 1, 0);
            if (k == 2) OffsetRect(&t2, 0, -1);
            if (k == 3) OffsetRect(&t2, 0, 1);
            DrawTextW(mdc, txt, -1, &t2, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        }
        unsigned char* p1 = (unsigned char*)malloc((size_t)w * h * 4);
        if (p1) {
            memcpy(p1, bits, (size_t)w * h * 4);
            // pass 2: glyph coverage (white text on black)
            HBRUSH bb = CreateSolidBrush(RGB(0, 0, 0));
            FillRect(mdc, &fill, bb); DeleteObject(bb);
            SetTextColor(mdc, RGB(255, 255, 255));
            DrawTextW(mdc, txt, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            out = (unsigned char*)calloc((size_t)w * h, 4);
            if (out) for (int i = 0; i < w * h; i++) {
                int glyph = ((const unsigned char*)bits)[i * 4 + 1];  // G of white
                int line = 255 - p1[i * 4 + 1];                      // outline cov.
                int al = glyph > line ? glyph : line;
                unsigned char* dp = out + i * 4;
                dp[0] = dp[1] = dp[2] = (glyph >= line) ? 255 : 0;
                dp[3] = (unsigned char)al;
            }
            free(p1);
        }
        SelectObject(mdc, ob);
    }
    if (hb) DeleteObject(hb);
    SelectObject(mdc, of);
    DeleteObject(f);
    DeleteDC(mdc);
    ReleaseDC(NULL, sdc);
    if (out) { *outW = w; *outH = h; }
    return out;
}

// Pills: "Previous" / "Next" or CN 上一页 / 下一页 (white text, black outline)
// composited onto the built-in 89x33 DialogButton2 plate.  The plate carries
// the native look AND the native hover glow (pass g_btnHover / g_btnPress for
// the hover / pressed states).  This replaces the small 69x17 PNG art so the
// Chinese edition gets the same button style and size as the English one.
static unsigned char* RenderBtn(const wchar_t* txt, int* outW, int* outH,
                                const unsigned char* dib) {
    *outW = 89; *outH = 33;
    unsigned char* plate = PlateToBgra(dib, 89, 33);
    if (!plate) return NULL;
    HDC sdc = GetDC(NULL);
    HDC mdc = CreateCompatibleDC(sdc);
    HFONT f = CreateFontA(-13, 0, 0, 0, FW_BOLD, 0, 0, 0,
        g_en ? ANSI_CHARSET : DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0,
        g_en ? "Tahoma" : "Microsoft YaHei");
    HGDIOBJ of = SelectObject(mdc, f);
    BITMAPINFO bi; ZeroMemory(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = 89; bi.bmiHeader.biHeight = -33;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = NULL;
    HBITMAP hb = CreateDIBSection(sdc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (hb && bits) {
        HGDIOBJ ob = SelectObject(mdc, hb);
        RECT fill = { 0, 0, 89, 33 };
        RECT tr = { 0, 0, 89, 33 };
        HBRUSH wb = CreateSolidBrush(RGB(255, 255, 255));
        FillRect(mdc, &fill, wb); DeleteObject(wb);
        SetBkMode(mdc, TRANSPARENT);
        SetTextColor(mdc, RGB(0, 0, 0));
        RECT t2;
        for (int k = 0; k < 4; k++) {
            t2 = tr;
            if (k == 0) OffsetRect(&t2, -1, 0);
            if (k == 1) OffsetRect(&t2, 1, 0);
            if (k == 2) OffsetRect(&t2, 0, -1);
            if (k == 3) OffsetRect(&t2, 0, 1);
            DrawTextW(mdc, txt, -1, &t2, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        }
        unsigned char* p1 = (unsigned char*)malloc((size_t)89 * 33 * 4);
        if (p1) {
            memcpy(p1, bits, (size_t)89 * 33 * 4);
            HBRUSH bb = CreateSolidBrush(RGB(0, 0, 0));
            FillRect(mdc, &fill, bb); DeleteObject(bb);
            SetTextColor(mdc, RGB(255, 255, 255));
            DrawTextW(mdc, txt, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            for (int i = 0; i < 89 * 33; i++) {
                int glyph = ((const unsigned char*)bits)[i * 4 + 1];
                int line = 255 - p1[i * 4 + 1];
                int ta = glyph > line ? glyph : line;   // text alpha
                if (ta > 0) {
                    plate[i * 4 + 0] = plate[i * 4 + 1] = plate[i * 4 + 2] =
                        (glyph >= line) ? 255 : 0;
                    if (ta > plate[i * 4 + 3]) plate[i * 4 + 3] = (unsigned char)ta;
                }
            }
            free(p1);
        }
        SelectObject(mdc, ob);
    }
    if (hb) DeleteObject(hb);
    SelectObject(mdc, of);
    DeleteObject(f);
    DeleteDC(mdc);
    ReleaseDC(NULL, sdc);
    return plate;
}

static void* IngMakeImage(u32 app, int w, int h, const unsigned char* bgra) {
    u32 base = g_base;
    u32 ctor = base + (g_en ? 0x5DA10u : 0x1584E0u);
    u32 expected = base + (g_en ? 0x1B13B4u : 0x299E3Cu);
    u32 obj = (u32)(uintptr_t)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, ING_IMG_SIZE);
    if (!obj) return NULL;
    ((IngCtorFn)(uintptr_t)ctor)((void*)(uintptr_t)obj, (void*)(uintptr_t)app);
    if (Rd32(obj) != expected) {
        LOG("ING: MemoryImage ctor check FAILED: vptr=%08X want %08X\n",
            Rd32(obj), expected);
        return NULL;
    }
    ((IngCreateFn)(uintptr_t)Rd32(expected + ING_SLOT_CREATE * 4))((void*)(uintptr_t)obj, w, h);
    ((IngGetBitsFn)(uintptr_t)Rd32(expected + ING_SLOT_GETBITS * 4))((void*)(uintptr_t)obj);
    ((IngSetModeFn)(uintptr_t)Rd32(expected + ING_SLOT_SETMODE * 4))((void*)(uintptr_t)obj, 1, 1);
    u32 iw = Rd32(obj + ING_IMG_W_OFF), ih = Rd32(obj + ING_IMG_H_OFF);
    u32 bits = Rd32(obj + ING_IMG_BITS_OFF);
    if (iw != (u32)w || ih != (u32)h || !bits ||
        !IngReadable((const void*)(uintptr_t)bits, (size_t)w * h * 4)) {
        LOG("ING: MemoryImage bad: %ux%u bits=%08X (want %dx%d)\n", iw, ih, bits, w, h);
        return NULL;
    }
    memcpy((void*)(uintptr_t)bits, bgra, (size_t)w * h * 4);
    ((IngVoidFn)(uintptr_t)Rd32(expected + ING_SLOT_BITS * 4))((void*)(uintptr_t)obj);
    return (void*)(uintptr_t)obj;
}

static void IngBlt(u32 dest, u32 blt, void* img, int x, int y, int w, int h,
                   const IngRect* clip, int mode) {
    IngColor white = { 255, 255, 255, 255 };
    IngRect src = { 0, 0, w, h };
    ((IngBltFn)(uintptr_t)blt)((void*)(uintptr_t)dest, img, (float)x, (float)y,
                               &src, clip, &white, mode, 0.0, w * 0.5f, h * 0.5f);
}

static void IngDraw(void* graphics) {
    u32 gfx = (u32)(uintptr_t)graphics;
    u32 dest = Rd32(gfx + ING_GFX_IMAGE_OFF);
    if (!dest) return;
    u32 dvt = Rd32(dest);
    if (dvt < g_base || dvt >= g_base + 0x400000) return;
    u32 blt = Rd32(dvt + ING_SLOT_BLT * 4);
    if (blt < g_base || blt >= g_base + 0x400000) return;
    IngRect clip;
    clip.x = (int)Rd32(gfx + ING_GFX_CLIP_OFF);
    clip.y = (int)Rd32(gfx + ING_GFX_CLIP_OFF + 4);
    clip.w = (int)Rd32(gfx + ING_GFX_CLIP_OFF + 8);
    clip.h = (int)Rd32(gfx + ING_GFX_CLIP_OFF + 12);
    if (clip.w <= 0 || clip.h <= 0) { clip.x = 0; clip.y = 0; clip.w = 640; clip.h = 480; }
    int mode = (int)Rd32(gfx + ING_GFX_MODE_OFF);
    if (!g_ingLogOnce) {
        g_ingLogOnce = TRUE;
        LOG("ING: first draw gfx=%08X dest=%08X dvt=%08X blt=%08X mode=%d clip=%d,%d,%d,%d\n",
            gfx, dest, dvt, blt, mode, clip.x, clip.y, clip.w, clip.h);
    }
    // bottom-left / bottom-right corner pills; hover = glow plate, press sinks 2 px
    if (g_ingPrev) {
        void* im = (g_pressBtn == -1 && g_ingPrevP) ? g_ingPrevP
                 : (g_hoverBtn == -1 && g_ingPrevH) ? g_ingPrevH : g_ingPrev;
        int sink = (g_pressBtn == -1) ? 2 : 0;
        IngBlt(dest, blt, im, 6, 480 - g_prevH - 5 + sink, g_prevW, g_prevH, &clip, mode);
    }
    if (g_ingNext) {
        void* im = (g_pressBtn == 1 && g_ingNextP) ? g_ingNextP
                 : (g_hoverBtn == 1 && g_ingNextH) ? g_ingNextH : g_ingNext;
        int sink = (g_pressBtn == 1) ? 2 : 0;
        IngBlt(dest, blt, im, 640 - 6 - g_nextW, 480 - g_nextH - 5 + sink,
               g_nextW, g_nextH, &clip, mode);
    }
    // page label, flush to the bottom edge (display-only, never blocks clicks)
    int pg = g_page;
    if (pg < 0) pg = 0;
    if (pg > g_maxPage - 1) pg = g_maxPage - 1;
    if (g_ingLbl[pg])
        IngBlt(dest, blt, g_ingLbl[pg], (640 - g_ingLblW[pg]) / 2, 480 - g_ingLblH[pg],
               g_ingLblW[pg], g_ingLblH[pg], &clip, mode);
}

// called every frame from DrawTickHook (game thread); gfx = the Graphics*
// stack argument of the Fish Setup draw routine.  Everything is validated
// before use so a wrong signature can never crash the game.
static void IngOnDraw(void* gfx) {
    if (!g_ingOk || !gfx) return;
    __try {
        u32 g = (u32)(uintptr_t)gfx;
        if (!IngReadable((const void*)(uintptr_t)g, 0x50)) return;
        u32 img = Rd32(g + ING_GFX_IMAGE_OFF);
        if (!img || !IngReadable((const void*)(uintptr_t)img, ING_IMG_SIZE)) return;
        u32 ivt = Rd32(img);
        if (ivt < g_base + 0x10000 || ivt >= g_base + 0x400000) return;
        int cw = (int)Rd32(g + ING_GFX_CLIP_OFF + 8);
        int ch = (int)Rd32(g + ING_GFX_CLIP_OFF + 12);
        int cm = (int)Rd32(g + ING_GFX_MODE_OFF);
        if (cw < 0 || cw > 4096 || ch < 0 || ch > 4096) return;
        if (cm < 0 || cm > 64) return;
        IngDraw(gfx);
    } __except (EXCEPTION_EXECUTE_HANDLER) { }
}

// one-time image build, run from BtnWatch once the Fish Setup ctor has run
static void IngTick(void) {
    if (g_ingOk || g_ingTried) return;
    if (!g_app || !g_screen || !g_base) return;
    g_ingTried = TRUE;
    LOG("ING: init app=%08X base=%08X en=%d pages=%d\n", g_app, g_base, g_en, g_maxPage);
    u32 app = g_app;
    // native-style pills (89x33 DialogButton2 plate + text) for both editions,
    // with the plate's own hover glow / pressed states; PNG art is the fallback
    const wchar_t* prevTxt = g_en ? L"Previous" : L"上一页";
    const wchar_t* nextTxt = g_en ? L"Next"      : L"下一页";
    struct PillSet { void** n; void** hov; void** pr; int* pw; int* ph; };
    PillSet sets[2] = {
        { &g_ingPrev, &g_ingPrevH, &g_ingPrevP, &g_prevW, &g_prevH },
        { &g_ingNext, &g_ingNextH, &g_ingNextP, &g_nextW, &g_nextH },
    };
    const wchar_t* txts[2] = { prevTxt, nextTxt };
    const unsigned char* dibs[3] = { g_btnNormal, g_btnHover, g_btnPress };
    for (int si = 0; si < 2; si++) {
        int pw = 0, ph = 0;
        unsigned char* imgs[3] = { 0, 0, 0 };
        BOOL native = TRUE;
        for (int st = 0; st < 3; st++) {
            imgs[st] = RenderBtn(txts[si], &pw, &ph, dibs[st]);
            if (!imgs[st] && st == 0) { native = FALSE; break; }  // normal must win
            if (!imgs[st]) imgs[st] = imgs[0];                    // hover/press fall back
        }
        if (native) {
            LOG("ING: pill %d native 89x33 (normal/hover/press)\n", si);
        } else if (!g_en) {
            // fallback: 69x17 PNG art (normal state only, no glow)
            const char* fn = (si == 0) ? "pageprev.png" : "pagenext.png";
            imgs[0] = LoadPillArt(fn, &pw, &ph);
            LOG("ING: pill %d fallback %s %dx%d\n", si, fn, pw, ph);
        } else {
            imgs[0] = RenderBtn(txts[si], &pw, &ph, g_btnNormal);
        }
        for (int st = 0; st < 3; st++) {
            if (imgs[st]) {
                void* im = IngMakeImage(app, pw, ph, imgs[st]);
                if (im) { *sets[si].pw = pw; *sets[si].ph = ph; }
                switch (st) {
                    case 0: if (im) *sets[si].n = im; break;
                    case 1: if (im) *sets[si].hov = im; break;
                    case 2: if (im) *sets[si].pr = im; break;
                }
                free(imgs[st]);
            }
        }
    }
    int labels = 0;
    for (int i = 0; i < g_maxPage && i < PAGE_CAP; i++) {
        int lw = 0, lh = 0;
        unsigned char* p = RenderPageLabel(i, &lw, &lh);
        if (p) {
            g_ingLbl[i] = IngMakeImage(app, lw, lh, p);
            if (g_ingLbl[i]) { g_ingLblW[i] = lw; g_ingLblH[i] = lh; labels++; }
            free(p);
        }
    }
    if (g_ingPrev && g_ingNext) {
        g_ingOk = TRUE;
        LOG("ING: ready pills=%dx%d/%dx%d labels=%d/%d\n",
            g_prevW, g_prevH, g_nextW, g_nextH, labels, g_maxPage);
    } else {
        LOG("ING: init FAILED - keeping the overlay strip visible\n");
    }
}

// ================= draw heartbeat (0x482EB0) =================
// First 5 bytes are: 55 8B EC 6A FF  (push ebp; mov ebp,esp; push -1)
// No relative branches, so replaying them is completely safe.
static DWORD g_d_resume = 0;
static DWORD g_d_ret = 0;
static void TankRestore();
// Runs when the Fish Setup draw RETURNS (see DrawTickHook): the screen has
// finished painting for this frame, so whatever we blit now survives until
// the next frame paints over it.  At thunk entry [esp] = the thiscall's
// Graphics* argument (caller-cleans), [esp+4] = the caller's real return
// address (stashed here by DrawTickHook).
static void __declspec(naked) DrawPostThunk() {
    __asm {
        mov eax, [esp-4]      // gfx: Draw ends with "ret 4" (callee cleans its one
                              // stack arg), so at thunk entry esp sits just above
                              // the already-popped arg slot
        push eax
        call IngOnDraw        // cdecl - caller cleans its own argument
        add esp, 4
        // Draw's "ret 4" already consumed the return slot: at this point esp
        // is exactly the caller's post-call esp and [esp] is the CALLER'S
        // stack, not a return address.  Jump back to the stashed original.
        push dword ptr [g_d_ret]
        ret
    }
}
__declspec(naked) static void DrawTickHook() {
    __asm {
        ; on entry stack = [ret][gfx]; ECX = this = SimFishScreen*
        ; NOTE: no pushad here -- the original body rebuilds its frame as
        ; "push ebp / mov ebp,esp", so ebp-relative locals only line up if we
        ; swap the return address BEFORE starting that prologue.  A pushad
        ; between entry and push ebp shifts ebp down 32 bytes and every
        ; [ebp+8]/[ebp-x] access in Draw's body reads garbage (silent exit).
        mov eax, ecx
        cmp eax, 0x10000
        jb  NOBOARD
        mov dword ptr [g_boardLive], eax
    NOBOARD:
        inc dword ptr [g_drawCount]
        ; 2026-11-20 SPLIT: ScanTick was name-system diagnostics only.  The
        ; draw heartbeat stays (BtnWatch uses g_drawCount), but no name work.
        ; reroute this call's return so IngOnDraw runs AFTER the original draw
        mov eax, [esp]                    ; original return address
        mov dword ptr [g_d_ret], eax
        mov dword ptr [esp], OFFSET DrawPostThunk
        push ebp                          ; exact original prologue: [ebp+8] = gfx
        mov ebp, esp
        push 0FFFFFFFFh
        jmp dword ptr [g_d_resume]    ; 0x482EB5: original body -> DrawPostThunk
    }
}

// ================= name draw hook (0x40C930 GameObject::DrawName) =========
// Recovered from the exe, and it confirms every offset we rely on:
//     0x40C937  mov esi,ecx                 ; this
//     0x40C939  cmp dword [esi+0xDC],0      ; mName.size() == 0 -> skip
//     0x40C946  mov eax,[esi+0xA0]          ; mApp
//     0x40C94C  mov ecx,[eax+0x830]         ; mBoard
//     0x40C952  cmp byte [ecx+0x528],0      ; "show fish names" -> skip
// The prologue is 55 8B EC 83 EC 10 (7 bytes); we replace the first 5 and
// replay all 7 before resuming, so the frame is exactly as the game expects.
// Writing the name here - before the size test above - is the only guarantee
// that the label is drawn with a value no matter who cleared the field.
static DWORD g_nd_resume = 0;
static DWORD g_ndTick = 0;
__declspec(naked) static void NameDrawHook() {
    __asm {
        push eax
        push ecx                          ; 0x40C937 does mov esi,ecx -> must survive
        push edx
        push ebx                          ; callee-saved, used to hold `this`
        mov  ebx, ecx
        cmp  ebx, 0x10000
        jb   ND_SKIP
        push ebx
        call EnsureNameFlag               ; latches g_app from obj+0xA0, opens board+0x528
        add  esp, 4
        ; The full-set sweep (TankRestore) used to run from here, but it walked
        ; raw board slots and could touch non-fish objects - that is what broke
        ; memory and crashed on reopening the tank.  The four "je -> NOP" patches
        ; now make DrawName fire for every fish, so this single SyncName below
        ; already covers the whole tank with zero guessing.
        push 1                            ; allowCapture: learn a name typed in
        push dword ptr [ebx + 0xC4]       ; vtId          the fish-setup screen
        push ebx                          ; GameObject*
        call SyncName
        add  esp, 12
    ND_SKIP:
        pop  ebx
        pop  edx
        pop  ecx
        pop  eax
        push ebp
        mov  ebp, esp
        sub  esp, 0x10
        push esi                          ; 0x40C936 - the epilogue does pop esi!
        jmp  dword ptr [g_nd_resume]      ; 0x40C937
    }
}

// ================= DrawFish restore (0x40CF00) =================
// Fish::Draw (0x40D100) does, for EVERY fish on EVERY frame:
//     call 0x40CF00 (DrawFish -> draw body)
//     cmp dword [esi+0xDC], 0
//     je  skip   ; empty name -> DrawName is NEVER called
// So a fish whose mName is empty can never reach our DrawName hook: deadlock.
// Hooking DrawFish's entry writes the name BEFORE that test, so the game itself
// sees a non-empty name and calls DrawName -> the label finally appears.
// This follows the game's own per-frame draw loop: no g_objs cache, no board set.
// Prologue 55 8B EC 83 EC 20 (push ebp / mov ebp,esp / sub esp,0x20), ecx=this.
static DWORD g_df_resume = 0;
__declspec(naked) static void DrawFishHook() {
    __asm {
        push eax
        push ecx
        push edx
        push ebx
        mov  ebx, ecx                     ; this = GameObject* (Fish*)
        cmp  ebx, 0x10000
        jb   DF_SKIP
        ; vtable must point into the game exe -> reject widgets / recycled heap
        mov  eax, dword ptr [ebx]
        cmp  eax, dword ptr [g_base]
        jb   DF_SKIP
        sub  eax, dword ptr [g_base]
        cmp  eax, 0x400000
        jae  DF_SKIP
        push ebx
        call EnsureNameFlag               ; latch g_app, force board+0x528 on
        add  esp, 4
        push 1                            ; allowCapture=TRUE: learn names here
        push dword ptr [ebx + 0xC4]       ; vtId
        push ebx                          ; GameObject*
        call SyncName
        add  esp, 12
    DF_SKIP:
        pop  ebx
        pop  edx
        pop  ecx
        pop  eax
        push ebp
        mov  ebp, esp
        sub  esp, 0x20
        jmp  dword ptr [g_df_resume]      ; 0x40CF06
    }
}

// ================= capacity expansion (0x49F4A0) =================
// GetNextVirtualTankId() original logic:
//     max = (bubbulator ? 20 : 10);  bool occupied[20];
//     for each object: if (0 <= id < max) occupied[id] = true;
//     for (i=0;i<max;i++) if (!occupied[i]) return i;
//     return -1;
// We keep the original scan (it already walks the whole object set for us) and
// only fix the tail: remember the largest id we saw, and when the original
// would answer -1, hand out maxId+1 instead (which is guaranteed free).
static DWORD g_entry_resume = 0, g_ids_resume = 0;

__declspec(naked) static void EntryHook() {
    __asm {
        mov dword ptr [g_maxSeen], 0
        inc dword ptr [g_scanCount]
        push ebp
        mov ebp, esp
        sub esp, 0x28
        jmp dword ptr [g_entry_resume]   ; 0x49F4A6
    }
}

// English build: same function, 0x24 local bytes instead of 0x28.
__declspec(naked) static void EntryHookEN() {
    __asm {
        mov dword ptr [g_maxSeen], 0
        inc dword ptr [g_scanCount]
        push ebp
        mov ebp, esp
        sub esp, 0x24
        jmp dword ptr [g_entry_resume]   ; 0x53A896
    }
}

__declspec(naked) static void IdScanHook() {
    __asm {
        mov eax, dword ptr [eax + 0xC4]   ; eax = mVirtualTankId
        push eax
        inc eax
        jle DONE                          ; id < 0 -> live board object, ignore
        cmp eax, TANK_MAX + 1             ; id >= TANK_MAX -> pet / shadow copy
        jae DONE
        cmp eax, dword ptr [g_maxSeen]
        jbe DONE
        mov dword ptr [g_maxSeen], eax    ; remember id+1
    DONE:
        pop eax
        jmp dword ptr [g_ids_resume]      ; 0x49F546 (test eax,eax)
    }
}

// English build: the GameObject* arrives in EDX and the id sits at +0xAC.
__declspec(naked) static void IdScanHookEN() {
    __asm {
        mov eax, dword ptr [edx + 0xAC]
        push eax
        inc eax
        jle DONE_EN
        cmp eax, TANK_MAX + 1
        jae DONE_EN
        cmp eax, dword ptr [g_maxSeen]
        jbe DONE_EN
        mov dword ptr [g_maxSeen], eax
    DONE_EN:
        pop eax
        jmp dword ptr [g_ids_resume]      ; 0x53A927 (test eax,eax)
    }
}

// 2026-11-20: MOVED from 0x49F57C to the epilogue at 0x49F582.
// The original has `je 0x49F57F` at 0x49F575 -- the "free slot found" branch,
// taken by buying the FIRST fish into an empty tank.  The old 6-byte E9 patch
// at 0x49F57C covered 0x49F57F, so that je landed in the middle of our jump
// bytes -> stack wrecked -> __security_check_cookie failed (0xC0000409) at
// 0x49F58C.  0x49F582 is reached by fall-through from both paths and is not a
// jump target, so it is safe.  EAX already holds the original result here:
// -1 when all 20 native slots are full, else the found free index.
static DWORD g_res_resume = 0;            // 0x49F587 (call __security_check_cookie)
__declspec(naked) static void ResultHook() {
    __asm {
        cmp eax, -1
        jne  KEEP                         ; a real free slot was found: keep it
        mov eax, dword ptr [g_maxSeen]    ; native scan returned -1: expand
        cmp eax, TANK_MAX
        jb   KEEP
        mov eax, -1                       ; truly full (max id >= TANK_MAX)
    KEEP:
        pop  edi                          ; replay 0x49F582: pop edi
        pop  esi                          ; replay 0x49F583: pop esi
        xor  ecx, ebp                     ; replay 0x49F584: xor ecx,ebp (canary)
        pop  ebx                          ; replay 0x49F586: pop ebx
        jmp  dword ptr [g_res_resume]     ; 0x49F587: call __security_check_cookie
    }
}

// English build: both paths (free slot found / none free) converge on
// 0x53A961 `mov ecx,[ebp-4]`, right after the optional `or eax,-1`.
// The replay is mov ecx,[ebp-4] / pop edi / xor ecx,ebp, then resume at
// 0x53A967 (pop esi) -- the patched 5 bytes are 8B 4D FC 5F 33.
__declspec(naked) static void ResultHookEN() {
    __asm {
        cmp eax, -1
        jne  KEEP_EN
        mov eax, dword ptr [g_maxSeen]
        cmp eax, TANK_MAX
        jb   KEEP_EN
        mov eax, -1
    KEEP_EN:
        mov  ecx, dword ptr [ebp - 4]
        pop  edi
        xor  ecx, ebp
        jmp  dword ptr [g_res_resume]     ; 0x53A967: pop esi
    }
}

// ================= rebuild (call SwitchToSimFishScreen) =================
// The constructor dereferences mApp->mBoard ([app+0x830]) on its very first
// lines, so rebuilding while no tank is loaded (main menu / leaving a tank)
// faults at 0x48F942.  Never rebuild without a live board.
typedef void (__thiscall *PFN_REBUILD)(void*);
static BOOL BoardAlive() {
    if (!g_app) return FALSE;
    const DWORD oBoard = g_en ? 0x730 : 0x830;   // WinFishApp::mBoard
    if (!MemReadable((void*)g_app, oBoard + 4)) return FALSE;
    DWORD board = *(DWORD*)(g_app + oBoard);
    if (!board || board < 0x10000) return FALSE;
    return MemReadable((void*)board, 0x140);
}
static void RebuildScreen() {
    if (!BoardAlive()) {
        LOG("Rebuild skipped: no board (app=%08X)\n", g_app);
        return;
    }
    PFN_REBUILD fn = (PFN_REBUILD)ADP(A.rebuild);
    LOG("Rebuild: call 0x%08X app=%08X page=%d\n", ADP(A.rebuild), g_app, g_page);
    fn((void*)g_app);
    LOG("Rebuild: returned\n");
}

// ================= name upkeep =================
// The build clears fish names out from under us (observed: a name written during
// the ctor pass was already 0 again one tick later), so the display could never
// see it.  Two layers keep them alive:
//   1) FrameRestore - writes missing names right before the screen draws, so the
//      labels read a populated field no matter who cleared it.
//   2) the 800 ms timer - captures names the player typed into our own file.
static void FrameRestore() {
    if (g_en) return;                    // names: Chinese build only (see SyncName)
    if (!g_objCount) return;
    int n = g_objCount < MAXOBJ ? g_objCount : MAXOBJ;
    int empty = 0;
    for (int i = 0; i < n; i++) {
        DWORD o = g_objs[i];
        if (!ObjAlive(o, g_objVt[i])) continue;
        if (*(SIZE_T*)(o + NAME_SZ) == 0) empty++;
        SyncName(o, g_objVt[i], FALSE);       // restore only, no disk IO per frame
    }
    if ((InterlockedIncrement(&g_frameN) % 300) == 0)
        LOG("frame state: %d objs, %d were empty before restore\n", n, empty);
}

// ---- tank-side keeper -------------------------------------------------------
// Names typed by the player live only in the GameObject; the Chinese build
// never writes them back on load, so every time the tank re-creates its objects
// (leaving to the menu, restarting a level, buying a fish) the labels go blank
// again.  While the tank is running there is no setup-screen draw hook to lean
// on, so we walk the board's own object set (the very container the setup
// screen iterates - captured by FilterHook) from the game's message loop.
static BOOL ObjLooksValid(DWORD o) {
    if (!o || o < 0x10000) return FALSE;
    if (!MemReadable((void*)o, 0xE8)) return FALSE;
    DWORD vptr = *(DWORD*)o;
    if (vptr < g_base + 0x80000) return FALSE;
    if (vptr >= g_base + 0x400000) return FALSE;
    int id = *(int*)(o + 0xC4);
    return (id >= -2 && id < TANK_MAX);
}

static int g_walkLog = 0;
// Walk one candidate container and repair every virtual-tank fish in it.
// Node shape comes straight from the game's own loop (0x48F942/0x48F9E8):
//     set   = *(board + 0x134)
//     node  = *(set)                     first node
//     obj   = *(node + 0xC)              GameObject*
//     next  = *(node + 0)                node + 0 is the forward link
static int WalkRestore(DWORD cont, int* seenOut, int* fixedOut) {
    *seenOut = 0; *fixedOut = 0;
    if (!cont || cont < 0x10000) return 0;
    if (!MemReadable((void*)cont, 0x20)) return 0;
    DWORD head = *(DWORD*)cont;
    if (!head || head < 0x10000) return 0;
    if (!MemReadable((void*)head, 0x20)) return 0;

    int seen = 0, real = 0, fixed = 0;
    DWORD node = head, prev = 0;
    for (; node && seen < 200; seen++) {
        if (!MemReadable((void*)node, 0x20)) break;
        DWORD obj = *(DWORD*)(node + 0xC);
        if (!ObjLooksValid(obj)) obj = *(DWORD*)(node + 0x10);   // alt packing
        if (ObjLooksValid(obj)) {
            int vt = *(int*)(obj + 0xC4);
            if (vt >= 0 && vt < TANK_MAX) {
                real++;
                if (g_walkLog < 24) {
                    g_walkLog++;
                    LOG("  walk: node=%08X obj=%08X vt=%d sz=%d\n",
                        node, obj, vt, (int)*(SIZE_T*)(obj + NAME_SZ));
                }
                if (SyncName(obj, vt, TRUE)) fixed++;
            }
        }
        DWORD next = *(DWORD*)node;
        if (!next || next == head || next == prev) break;        // walked the ring
        prev = node;
        node = next;
    }
    *seenOut = seen; *fixedOut = fixed;
    return real;
}

// Layout dump - only used while something is still wrong, so the log tells us
// exactly where the objects live instead of us guessing again.
static LONG g_dumps = 0;
static void DumpWorld(DWORD board) {
    if (InterlockedIncrement(&g_dumps) > 6) return;
    DWORD set = 0;
    LOG("--- dump #%d board=%08X ---\n", (int)g_dumps, board);
    if (MemReadable((void*)(board + 0x134), 4)) {
        set = *(DWORD*)(board + 0x134);
        LOG("  board+134 = %08X\n", set);
    }
    if (set && MemReadable((void*)set, 0x20)) {
        DWORD head = *(DWORD*)set;
        LOG("  set=%08X head=%08X size=%d\n", set, head,
            MemReadable((void*)(set + 8), 4) ? *(int*)(set + 8) : -1);
        DWORD node = head;
        for (int k = 0; k < 6 && node && MemReadable((void*)node, 0x20); k++) {
            DWORD obj = *(DWORD*)(node + 0xC);
            int vt = ObjLooksValid(obj) ? *(int*)(obj + 0xC4) : -99;
            int sz = ObjLooksValid(obj) ? (int)*(SIZE_T*)(obj + NAME_SZ) : -1;
            LOG("   n%d node=%08X next=%08X p8=%08X pC=%08X vt=%d sz=%d\n",
                k, node, *(DWORD*)node, *(DWORD*)(node + 8), obj, vt, sz);
            DWORD nx = *(DWORD*)node;
            if (!nx || nx == head) break;
            node = nx;
        }
    }
    for (int i = 0; i < g_objCount && i < 6; i++)
        LOG("  cache[%d] %08X vt=%d alive=%d sz=%d\n", i, g_objs[i], g_objVt[i],
            (int)ObjAlive(g_objs[i], g_objVt[i]),
            ObjAlive(g_objs[i], g_objVt[i]) ? (int)*(SIZE_T*)(g_objs[i] + NAME_SZ) : -1);

    // Sweep the first 2 KB of the board for slots that point straight at a live
    // virtual-tank fish (vtable in exe, 0<=vt<TANK_MAX).  This reveals mFishList
    // / mGameObjectSet without us having to guess any container offset.
    int hits = 0;
    for (DWORD off = 0; off < 0x800 && hits < 40; off += 4) {
        if (!MemReadable((void*)(board + off), 4)) continue;
        DWORD p = *(DWORD*)(board + off);
        if (!ObjLooksValid(p)) continue;
        int vt = *(int*)(p + 0xC4);
        if (vt < 0 || vt >= TANK_MAX) continue;
        LOG("  board+%03X -> obj %08X vt=%d sz=%d\n", off, p, vt,
            (int)*(SIZE_T*)(p + NAME_SZ));
        hits++;
    }
    LOG("  board fish-slot hits=%d\n", hits);

    // Also dump the raw bytes of the draw-path fish we do have, plus what its
    // vtable-adjacent memory looks like, so we can anchor the object layout.
    if (g_objCount && MemReadable((void*)g_objs[0], 0xE8)) {
        DWORD o = g_objs[0];
        LOG("  sample obj %08X bytes C0..E8:", o);
        for (DWORD a = 0xC0; a < 0xE8; a += 4)
            LOG(" %08X", *(DWORD*)(o + a));
        LOG("\n");
    }
}

// The mGameObjectSet walk turned out to be a dead end (only the sentinel node;
// the Chinese build never repopulates it on load).  But every virtual-tank fish
// object is still referenced somewhere in the board's first 2 KB - DumpWorld
// proved that (board+0x114/0x140/0x44C.. all point at live fish).  So sweep those
// slots directly and repair every fish we can reach.  This is container-agnostic.
static int SweepBoardNames(DWORD board) {
    static DWORD seen[128];
    int nseen = 0, fixed = 0, real = 0;
    for (DWORD off = 0; off < 0x800; off += 4) {
        if (!MemReadable((void*)(board + off), 4)) continue;
        DWORD p = *(DWORD*)(board + off);
        if (!ObjLooksValid(p)) continue;
        int vt = *(int*)(p + 0xC4);
        if (vt < 0 || vt >= TANK_MAX) continue;
        // Skip anything whose mName slot is not a constructed wstring.  Widgets
        // and other objects also sit in board slots with +0xC4==0; touching them
        // (capture or repair) corrupts them and crashes the game on reopen.
        SIZE_T r = *(SIZE_T*)(p + NAME_RES);
        if (r != 7 && !(r > 7 && r <= 512)) continue;
        BOOL dup = FALSE;
        for (int i = 0; i < nseen; i++) if (seen[i] == p) { dup = TRUE; break; }
        if (dup) continue;
        if (nseen < 128) seen[nseen++] = p;
        real++;
        if (SyncName(p, vt, TRUE)) fixed++;
    }
    return real ? (fixed ? fixed : -real) : 0;   // negative = found but nothing to fix
}

// Last resort: the board points at the object set somewhere in its first 2 KB.
static DWORD ScanForCont(DWORD board) {
    for (DWORD off = 0; off < 0x800; off += 4) {
        DWORD* slot = (DWORD*)(board + off);
        if (!MemReadable(slot, 4)) continue;
        DWORD p = *slot;
        if (!p || p < 0x10000 || p == board) continue;
        if (!MemReadable((void*)p, 0x20)) continue;
        DWORD first = *(DWORD*)p;
        if (!first || first < 0x10000 || first == p) continue;
        if (!MemReadable((void*)first, 0x20)) continue;
        DWORD obj = *(DWORD*)(first + 0xC);
        if (ObjLooksValid(obj) && *(int*)(obj + 0xC4) >= 0) {
            LOG("tank: cont discovered board+%03X -> %08X obj=%08X\n", off, p, obj);
            return p;
        }
    }
    return 0;
}

static void TankRestore() {
    if (g_en) return;                    // names: Chinese build only (see SyncName)
    // IMPORTANT: 0x482EB0's ECX is the SimFishScreen*, NOT the Board*.
    // The log proved it: g_boardLive (02E435E0) == OnCtor's screen pointer.
    // Recover the real board through the app object, reachable two ways:
    //   (a) g_app latched by Fish Setup ctor or by EnsureNameFlag (obj+0xA0)
    //   (b) SimFishScreen+0xA4 = WinFishApp*  (works on a cold start)
    DWORD app = g_app;
    if (!app || app < 0x10000 || !MemReadable((void*)(app + 0x834), 4)) {
        if (g_boardLive > 0x10000 && MemReadable((void*)(g_boardLive + 0xA8), 4))
            app = *(DWORD*)(g_boardLive + 0xA4);
    }
    if (!app || app < 0x10000 || !MemReadable((void*)(app + 0x834), 4)) return;
    g_app = app;                                   // reuse for the page path
    DWORD board = *(DWORD*)(app + 0x830);
    if (!board || board < 0x10000) return;                 // no tank drawn yet
    if (!MemReadable((void*)(board + 0x540), 4)) return;

    // Entering a (new) tank: re-read the name table straight from the saves so
    // anything renamed in a previous session is known before we start filling.
    if (board != g_lastBoard) {
        g_lastBoard = board;
        LOG("tank: board changed -> %08X, reload names from save\n", board);
        DbLoad();
        SeedFromSaves();
    }

    // "show fish names" byte the DrawName check reads (board+0x528).  If it is
    // clear nothing is painted in the tank at all, which is exactly the symptom.
    // The Chinese build also drops it on load, so keep it on.
    if (*(BYTE*)(board + 0x528) == 0) {
        *(BYTE*)(board + 0x528) = 1;
        if (g_flagFixes < 3) { g_flagFixes++; LOG("tank: names flag was off -> forced on\n"); }
    }

    LONG tick = InterlockedIncrement(&g_frameN);
    BOOL verbose = (tick % 20) == 1;

    int seen = 0, fixed = 0, real = 0;

    // 0) PRIMARY: sweep every board slot that points at a live fish.  The set
    //    walk below is unreliable on the Chinese build, but these references
    //    are always present (verified in the board dump).
    int swept = SweepBoardNames(board);
    if (swept > 0) { real = swept; fixed = swept; }
    else if (swept < 0) { real = -swept; fixed = 0; }

    // 1) the game's own pointer: *(board+0x134) -> object set
    DWORD set = *(DWORD*)(board + 0x134);
    int rs = 0, fs = 0;
    int rr = WalkRestore(set, &rs, &fs);
    if (rr > real) { real = rr; }
    fixed += fs;

    // 2) whatever the filter hook captured (board+0x11C is NOT the set, but keep
    //    it as a fallback for rebuilds that still use the old layout)
    if (real == 0 && g_cont && g_cont != set) {
        int s2 = 0, f2 = 0;
        int r2 = WalkRestore(g_cont, &s2, &f2);
        if (r2 > real) { real = r2; seen = s2; fixed += f2; }
    }

    // 3) last resort scan
    if (real == 0 && (tick % 4) == 0) {
        DWORD c2 = ScanForCont(board);
        if (c2 && c2 != set) {
            int s2 = 0, f2 = 0;
            real = WalkRestore(c2, &s2, &f2);
            seen = s2; fixed += f2;
            if (real > 0) { g_cont = c2; LOG("tank: using scanned set %08X\n", c2); }
        }
    }

    if (verbose || (fixed && g_fixCount < 40))
        LOG("tank tick: board=%08X set=%08X nodes=%d fish=%d fixed=%d\n",
            board, set, seen, real, fixed);
    if (tick <= 3 || (real == 0 && (tick % 10) == 0)) DumpWorld(board);
}

// Kept for the page-change path only: never call this from a timer, the game
// dereferences mBoard on the first line of the ctor and there is no board while
// the main menu is up (that was the 0x48F942 crash).
static void RestoreAndRefresh() {
    if (!g_objCount || !g_app) return;
    int n = g_objCount;
    for (int i = 0; i < n; i++) {
        DWORD o = g_objs[i];
        if (!ObjAlive(o, g_objVt[i])) continue;
        SyncName(o, g_objVt[i], TRUE);        // capture typed names / restore
    }
}

// ================= button window =================
// pager strip size: two 84x28 pills + page text in between
#define PG_BTN_W 84
#define PG_BTN_H 28

static void DrawGoldButton(HDC hdc, int x, int y, int w, int h, const char* txt) {
    RECT r = { x, y, x + w, y + h };
    HBRUSH face = CreateSolidBrush(RGB(198, 156, 74));
    HBRUSH edge = CreateSolidBrush(RGB(92, 62, 22));
    HPEN   pen  = CreatePen(PS_SOLID, 2, RGB(92, 62, 22));
    HGDIOBJ ob = SelectObject(hdc, face);
    HGDIOBJ op = SelectObject(hdc, pen);
    RoundRect(hdc, x, y, x + w, y + h, 8, 8);
    SelectObject(hdc, op);
    SelectObject(hdc, ob);
    DeleteObject(pen); DeleteObject(edge); DeleteObject(face);

    RECT tr = { x, y, x + w, y + h };
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(255, 245, 210));
    DrawTextA(hdc, txt, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    (void)r;
}

// --- game-art pill buttons: DialogButton2.gif plates in 3 states ---
static HBITMAP g_pgN = 0, g_pgH = 0, g_pgP = 0;
static int     g_pgW = 0, g_pgHt = 0;
static BOOL    g_trackMouse = FALSE;

static HBITMAP LoadDibBitmap(const unsigned char* dib, int* wOut, int* hOut) {
    const BITMAPINFOHEADER* bih = (const BITMAPINFOHEADER*)dib;
    HDC sdc = GetDC(NULL);
    void* pbits = NULL;
    HBITMAP hb = CreateDIBSection(sdc, (const BITMAPINFO*)bih,
                                  DIB_RGB_COLORS, &pbits, NULL, 0);
    ReleaseDC(NULL, sdc);
    if (hb && pbits) {
        memcpy(pbits, dib + sizeof(BITMAPINFOHEADER), bih->biSizeImage);
        if (wOut) *wOut = bih->biWidth;
        if (hOut) *hOut = bih->biHeight;
    }
    return hb;
}

static void LoadPagerPlates(void) {
    if (g_pgN) return;
    g_pgN = LoadDibBitmap(g_btnNormal, &g_pgW, &g_pgHt);
    g_pgH = LoadDibBitmap(g_btnHover, NULL, NULL);
    g_pgP = LoadDibBitmap(g_btnPress, NULL, NULL);
    LOG("btn: pager plates loaded %dx%d (normal/hover/press)\n", g_pgW, g_pgHt);
}

// which pill owns this x?  pills sit at 6..90 and wd-90..wd-6
static int PgZone(int x, int wd) {
    return (x >= 4 && x < 92) ? -1 : (x >= wd - 92 && x <= wd - 4) ? 1 : 0;
}

static void DrawTextOutlined(HDC hdc, RECT tr, const wchar_t* s) {
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(0, 0, 0));
    RECT t2;
    t2 = tr; OffsetRect(&t2, -1, 0); DrawTextW(hdc, s, -1, &t2,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    t2 = tr; OffsetRect(&t2, 1, 0); DrawTextW(hdc, s, -1, &t2,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    t2 = tr; OffsetRect(&t2, 0, -1); DrawTextW(hdc, s, -1, &t2,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    t2 = tr; OffsetRect(&t2, 0, 1); DrawTextW(hdc, s, -1, &t2,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SetTextColor(hdc, RGB(255, 255, 255));
    DrawTextW(hdc, s, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

static void DrawPillBtn(HDC hdc, int x, int y, int which) {
    if (!g_pgN) return;
    HBITMAP plate = (g_pressBtn == which) ? g_pgP
                  : (g_hoverBtn == which) ? g_pgH : g_pgN;
    HDC mdc = CreateCompatibleDC(hdc);
    HGDIOBJ op = SelectObject(mdc, plate);
    // pressed pill sinks 2 px like the in-game buttons
    int sink = (g_pressBtn == which) ? 2 : 0;
    TransparentBlt(hdc, x, y + sink, PG_BTN_W, PG_BTN_H - sink,
                   mdc, 0, 0, g_pgW, g_pgHt, RGB(1, 0, 0));
    SelectObject(mdc, op);
    DeleteDC(mdc);

    HFONT f = CreateFontA(14, 0, 0, 0, FW_BOLD, 0, 0, 0,
        g_en ? ANSI_CHARSET : DEFAULT_CHARSET,
        0, 0, CLEARTYPE_QUALITY, 0, g_en ? "Tahoma" : "Microsoft YaHei");
    HGDIOBJ of = SelectObject(hdc, f);
    RECT tr = { x, y + sink, x + PG_BTN_W, y + sink + PG_BTN_H - sink };
    // The strip must speak the build's own language: an all-English Steam UI
    // must not show Chinese glyphs.  "Previous" at 14 px bold Tahoma fits the
    // 84 px pill; the Chinese build keeps YaHei and 上一页/下一页.
    DrawTextOutlined(hdc, tr, (which < 0) ? (g_en ? L"Previous" : L"上一页")
                                          : (g_en ? L"Next"      : L"下一页"));
    SelectObject(hdc, of);
    DeleteObject(f);
}

static void PaintBtn(HDC hdc, RECT rc) {
    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    HBRUSH bg = CreateSolidBrush(RGB(1, 2, 3)); // color-key = transparent
    FillRect(hdc, &rc, bg);
    DeleteObject(bg);

    if (g_ingOk) {
        // The game draws the pager; this window only catches clicks on the two
        // corner pill zones (alpha 1 = invisible but not click-through).
        HBRUSH catchr = CreateSolidBrush(RGB(1, 1, 1));  // not the key colour
        RECT zl = { 4, 0, 92, h };
        RECT zr = { w - 92, 0, w - 4, h };
        FillRect(hdc, &zl, catchr);
        FillRect(hdc, &zr, catchr);
        DeleteObject(catchr);
        return;
    }
    LoadPagerPlates();
    if (g_pgN) {
        // game-style pills (help screen Previous/Next look)
        int by = (h - PG_BTN_H) / 2;
        DrawPillBtn(hdc, 6, by, -1);
        DrawPillBtn(hdc, w - 6 - PG_BTN_W, by, 1);
    } else {
        // plates unavailable: plain gold arrows still work
        HFONT fo = CreateFontA(17, 0, 0, 0, FW_BOLD, 0, 0, 0,
            DEFAULT_CHARSET, 0, 0, 0, 0, "Microsoft YaHei");
        HGDIOBJ oldo = SelectObject(hdc, fo);
        DrawGoldButton(hdc, 2, 2, 48, h - 4, "<<");
        DrawGoldButton(hdc, w - 50, 2, 48, h - 4, ">>");
        SelectObject(hdc, oldo);
        DeleteObject(fo);
    }

    // The strip is our own window, so it has to speak the same language as the
    // build it sits on: the Chinese build draws "第 1 / 5 页", the English
    // build must not show Chinese glyphs in the middle of an all-English UI.
    HFONT f = CreateFontA(15, 0, 0, 0, FW_BOLD, 0, 0, 0,
        g_en ? ANSI_CHARSET : DEFAULT_CHARSET, 0, 0, 0, 0,
        g_en ? "Tahoma" : "Microsoft YaHei");
    HFONT old = (HFONT)SelectObject(hdc, f);

    RECT r3 = { 92, 2, w - 92, h - 2 };
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(255, 235, 150));
    if (g_en) {
        char txt[32];
        wsprintfA(txt, "Page %d / %d", g_page + 1, g_maxPage);
        DrawTextA(hdc, txt, -1, &r3, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else {
        wchar_t txt[48];
        wsprintfW(txt, L"第 %d / %d 页", g_page + 1, g_maxPage);
        DrawTextW(hdc, txt, -1, &r3, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    SelectObject(hdc, old);
    DeleteObject(f);
}

static LRESULT CALLBACK BtnProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    // Fullscreen work is done on this thread, never inside the game's WndProc:
    // ChangeDisplaySettings broadcasts WM_DISPLAYCHANGE, and doing that while
    // the game is blocked in a message handler can deadlock it.
    if (m == WM_NCHITTEST) {
        // Only the two pill zones are interactive; everything else in
        // this strip (including the area over the game's own bottom
        // buttons) must pass clicks straight through.  Colour-key alone
        // proved unreliable here (with LWA_ALPHA also set some hosts
        // still hit-test the window), so decide explicitly.
        POINT pt = { (short)LOWORD(l), (short)HIWORD(l) };
        ScreenToClient(h, &pt);
        RECT rc; GetClientRect(h, &rc);
        if (PgZone(pt.x, rc.right - rc.left)) return HTCLIENT;
        return HTTRANSPARENT;
    }
    if (m == WM_MOUSEACTIVATE) {
        // Clicking a pill must not steal the foreground from the game:
        // activating this strip used to deactivate the game window
        // (music stops, screen dims) until the player clicked back.
        return MA_NOACTIVATE;
    }
    if (m == WM_PAINT) {
        // ING mode: alpha 1 keeps the two pill zones clickable but invisible
        // (colour-keyed pixels stay fully click-through).  Without ING the
        // strip still renders itself at full opacity as before.
        SetLayeredWindowAttributes(h, RGB(1, 2, 3), g_ingOk ? 1 : 255,
                                   LWA_COLORKEY | LWA_ALPHA);
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc); PaintBtn(dc, rc);
        EndPaint(h, &ps); return 0;
    }
    // Hotkeys live on this window, not on the game window: the game destroys
    // and recreates its main window when it changes display mode, which used to
    // silently kill F11 / Alt+Enter and leave the player stuck in fullscreen.
    if (m == WM_HOTKEY) {
        if (w == HK_NEXT) { if (g_gameHwnd) PostMessage(g_gameHwnd, WM_PAGE, (WPARAM)1, 0); return 0; }
        if (w == HK_PREV) { if (g_gameHwnd) PostMessage(g_gameHwnd, WM_PAGE, (WPARAM)-1, 0); return 0; }
        return 0;
    }
    if (m == WM_MOUSEMOVE) {
        int x = (short)LOWORD(l);
        RECT rc; GetClientRect(h, &rc);
        int nb = PgZone(x, rc.right - rc.left);
        if (nb != g_hoverBtn) {
            g_hoverBtn = nb;
            InvalidateRect(h, NULL, FALSE);
        }
        if (!g_trackMouse) {
            TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, h, 0 };
            if (TrackMouseEvent(&tme)) g_trackMouse = TRUE;
        }
        return 0;
    }
    if (m == WM_MOUSELEAVE) {
        g_trackMouse = FALSE;
        if (g_hoverBtn) { g_hoverBtn = 0; InvalidateRect(h, NULL, FALSE); }
        return 0;
    }
    if (m == WM_LBUTTONDOWN) {
        int x = (short)LOWORD(l);
        RECT rc; GetClientRect(h, &rc);
        int nb = PgZone(x, rc.right - rc.left);
        if (nb) {                          // game feel: sink now, page on release
            SetCapture(h);
            g_pressBtn = nb;
            InvalidateRect(h, NULL, FALSE);
        }
        return 0;
    }
    if (m == WM_LBUTTONUP) {
        if (g_pressBtn) {
            int x = (short)LOWORD(l);
            RECT rc; GetClientRect(h, &rc);
            int nb = PgZone(x, rc.right - rc.left);
            int dir = g_pressBtn;
            g_pressBtn = 0;
            ReleaseCapture();
            InvalidateRect(h, NULL, FALSE);
            if (nb == dir && g_gameHwnd)
                PostMessage(g_gameHwnd, WM_PAGE, (WPARAM)dir, 0);
        }
        return 0;
    }
    if (m == WM_CAPTURECHANGED) {
        g_pressBtn = 0;
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    if (m == WM_RBUTTONDOWN) return 0;
    return DefWindowProc(h, m, w, l);
}

// --- low-level mouse hook for the pill zones ---------------------------------
// The strip itself is WS_EX_TRANSPARENT, so every click falls through to the
// game; the two pill rects are handled here instead.  This is what makes the
// middle of the strip (page label / the area over the game's own bottom
// buttons) clickable again while the pills keep working.
static HHOOK g_pgMouseHook = 0;
static int   g_llDown = 0;             // pill currently held (-1 prev / 1 next)

static bool PgHitPill(POINT spt, int* zone) {
    if (!g_btnHwnd || !IsWindowVisible(g_btnHwnd)) return false;
    if (!g_ingOk || !g_btnShown) return false;
    RECT wr; GetWindowRect(g_btnHwnd, &wr);
    if (spt.x < wr.left || spt.x >= wr.right || spt.y < wr.top || spt.y >= wr.bottom)
        return false;
    RECT rc; GetClientRect(g_btnHwnd, &rc);
    int wd = rc.right - rc.left, ht = rc.bottom - rc.top;
    int x = spt.x - wr.left, y = spt.y - wr.top;
    if (y < ht - 34) return false;     // pills occupy the bottom 34 px only
    int nb = PgZone(x, wd);
    if (!nb) return false;
    *zone = nb;
    return true;
}

static LRESULT CALLBACK PgMouseProc(int code, WPARAM w, LPARAM l) {
    if (code == HC_ACTION && g_ingOk && g_btnShown && g_btnHwnd) {
        MSLLHOOKSTRUCT* ms = (MSLLHOOKSTRUCT*)l;
        int z = 0;
        bool hit = PgHitPill(ms->pt, &z);
        if (w == WM_MOUSEMOVE) {
            int nb = hit ? z : 0;
            if (nb != g_hoverBtn) { g_hoverBtn = nb; InvalidateRect(g_btnHwnd, NULL, FALSE); }
        } else if (w == WM_LBUTTONDOWN) {
            if (hit) {
                g_llDown = z; g_pressBtn = z;
                InvalidateRect(g_btnHwnd, NULL, FALSE);
                return 1;                  // swallow: never reaches the game
            }
        } else if (w == WM_LBUTTONUP) {
            if (g_llDown) {
                int dir = g_llDown;
                g_llDown = 0; g_pressBtn = 0;
                InvalidateRect(g_btnHwnd, NULL, FALSE);
                int z2 = 0;
                if (dir == (PgHitPill(ms->pt, &z2) ? z2 : 0) && g_gameHwnd)
                    PostMessage(g_gameHwnd, WM_PAGE, (WPARAM)dir, 0);
                return 1;
            }
        }
    }
    return CallNextHookEx(NULL, code, w, l);
}

// Owns the pager strip for the whole session.  A window is destroyed when its
// creating thread exits, so this thread parks in GetMessage() forever instead of
// returning like the start-up worker does.
static DWORD WINAPI BtnThread(LPVOID) {
    for (int i = 0; i < 200 && !g_gameHwnd; i++) Sleep(50);
    if (g_btnHwnd) return 0;              // another thread already owns it
    static bool s_warnedNoGame = false;
    if (!g_gameHwnd) {
        if (!s_warnedNoGame) { s_warnedNoGame = true; LOG("btn: game window not found yet\n"); }
        return 0;
    }
    WNDCLASSEX wc; ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = BtnProc;
    wc.hInstance = (HINSTANCE)GetModuleHandle(NULL);
    wc.lpszClassName = "TankPageBtn";
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    RegisterClassEx(&wc);
    // Parent = the game window, which makes this an OWNED window: it follows the
    // game's z-order instead of fighting for global topmost.
    g_btnHwnd = CreateWindowExA(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        "TankPageBtn", "", WS_POPUP, 0, 0, 272, 36,
        g_gameHwnd, 0, wc.hInstance, 0);
    if (!g_btnHwnd) { LOG("btn create failed\n"); return 0; }
    SetLayeredWindowAttributes(g_btnHwnd, RGB(1, 2, 3), 255, LWA_COLORKEY | LWA_ALPHA);
    RECT gr; if (g_gameHwnd) GetWindowRect(g_gameHwnd, &gr);
    else { gr.left = 100; gr.top = 100; gr.right = 900; gr.bottom = 700; }
    SetWindowPos(g_btnHwnd, NULL,
        gr.left + (gr.right - gr.left - 272) / 2, gr.top + 48,
        272, 36, SWP_NOZORDER | SWP_NOACTIVATE | SWP_HIDEWINDOW);
    // PgUp/PgDn are global hotkeys on this window.  F11 is registered here too:
    // once the game window is a borderless fullscreen the engine may not have
    // keyboard focus, and a WM_KEYDOWN that never arrives is exactly why the
    // player could not leave fullscreen.  RegisterHotKey is system-wide.
    // F11 / Alt+Enter belong to the loader's fullscreen module now (they work
    // even without this mod).  The strip only registers the paging keys.
    BOOL hk1 = RegisterHotKey(g_btnHwnd, HK_NEXT, 0, VK_NEXT);
    BOOL hk2 = RegisterHotKey(g_btnHwnd, HK_PREV, 0, VK_PRIOR);
    LOG("btn hwnd=%08X hotkeys PgDn=%d PgUp=%d\n", (DWORD)g_btnHwnd, hk1, hk2);
    g_pgMouseHook = SetWindowsHookExA(WH_MOUSE_LL, PgMouseProc,
                                      GetModuleHandleA(NULL), 0);
    LOG("btn: mouse hook %d\n", (int)(g_pgMouseHook != 0));
    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    return 0;
}

// ================= game WndProc subclass (main thread) =================
static void DoPage(int dir) {
    // Only valid while Fish Setup is on screen (the strip is visible then).
    // Paging from the aquarium has no board behind it and used to crash.
    if (!g_btnShown) { LOG("page ignored (not in fish setup)\n"); return; }
    int np = g_page + dir;
    if (np < 0) np = 0;
    if (np > g_maxPage - 1) np = g_maxPage - 1;
    if (np == g_page) { LOG("page unchanged (%d)\n", g_page); return; }
    g_page = np;
    LOG("WM_PAGE dir=%d -> page=%d pageStart=%d\n", dir, g_page, g_page * 20);
    RebuildScreen();
    if (g_btnHwnd) InvalidateRect(g_btnHwnd, NULL, TRUE);
}

static LRESULT CALLBACK GameProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_PAGE) { DoPage((int)w); return 0; }
    if (m == WM_TIMER && w == TIMER_FIX) { return 0; }   // no blind board sweeps
    if (m == WM_HOTKEY) {
        if (w == HK_NEXT) { DoPage(1);  return 0; }
        if (w == HK_PREV) { DoPage(-1); return 0; }
    }
    // F11 / Alt+Enter are owned by the loader's fullscreen module (its own
    // hotkey window + GetAsyncKeyState escape hatch); this subclass deliberately
    // does not touch them any more.  That also removes the old double-toggle
    // flicker: exactly one code path exists again.
    // Mouse wheel pages too - handy in fullscreen where there is no room to aim.
    if (m == WM_MOUSEWHEEL && g_btnShown) {
        int d = (short)HIWORD(w);
        if (d > 0) DoPage(-1); else if (d < 0) DoPage(1);
    }
    if (m == WM_MOVE || m == WM_SIZE) MoveOverlay();

    // The last and most reliable choke point for the "window grows back to a
    // desktop-sized popup" behaviour.  Every route - MoveWindow, SetWindowPos,
    // SetWindowPlacement, the frame itself - ends up here, and unlike an API
    // hook this one cannot be bypassed by a different entry point.  While the
    // mod is windowed the game simply is not allowed to give its window a frame
    // bigger than the 640x480 artwork.
    if (m == WM_WINDOWPOSCHANGING && pIQClamp) {
        WINDOWPOS* wp = (WINDOWPOS*)l;
        LONG st = GetWindowLongA(h, GWL_STYLE);
        BOOL needStyle = (st & WS_POPUP) != 0;
        if (wp && !(wp->flags & SWP_NOSIZE) &&
            (needStyle || wp->cx > 700 || wp->cy > 580)) {
            // Only the geometry is rewritten here.  Changing the window style
            // from inside the game's own WndProc re-enters this proc through
            // WM_STYLECHANGING and can deadlock the message pump.  The clamp
            // maths (and the fullscreen/busy guard) live in the loader now.
            int nx, ny, nw, nh;
            if (!pIQClamp(h, wp->cx, wp->cy, needStyle, &nx, &ny, &nw, &nh)) {
                return CallWindowProc(g_oldProc, h, m, w, l);
            }
            static LONG once = 0;
            if (InterlockedExchange(&once, 1) == 0)
                LOG("wp: engine wanted %dx%d (style %08X) -> %dx%d at (%d,%d)\n",
                    wp->cx, wp->cy, (DWORD)st, nw, nh, nx, ny);
            wp->cx = nw; wp->cy = nh;
            wp->x  = nx; wp->y  = ny;
            wp->flags &= ~(SWP_NOMOVE | SWP_NOSIZE);
        }
    }

    // Diagnostic: record every desktop mode change with its timestamp so the
    // source of the start-up flicker can be pinned down from the log.
    if (m == WM_DISPLAYCHANGE) {
        LOG("display: WM_DISPLAYCHANGE %ux%u bpp=%u\n",
            (unsigned)LOWORD(l), (unsigned)HIWORD(l), (unsigned)w);
    }

    // Note: the game always hides the system cursor and paints its own
    // software cursor (cursor_pointer / cursor_hand.gif); the "Custom Cursors"
    // option only switches which image it draws.  Over the pager pills the
    // game's own cursor is shown (the strip is transparent), so we never touch
    // SetCursor here -- that would draw a second cursor.
    return CallWindowProc(g_oldProc, h, m, w, l);
}

// Keeps the button strip visible only while the Fish Setup screen is drawing,
// re-binds to the game window if the game recreates it, and heals a desktop
// that some other code path left at 640x480.
static DWORD WINAPI BtnWatch(LPVOID) {
    LONG last = -1; int idle = 0; LONG lastScan = -1; int tick = 0;
    while (1) {
        Sleep(120);
        tick++;
        IngTick();   // ING init: build the in-game pager images once

        // Fullscreen requests (options dialog / Alt+Enter) are replayed by the
        // loader's watchdog now; this thread only owns the pager strip.

        // Entering fullscreen re-styles the window and the engine sometimes puts
        // its own WndProc back, which silently dropped every hotkey - the next
        // F11 then reached the engine's key handler, which tried to build a
        // fullscreen DirectDraw device, got DDERR_UNSUPPORTEDMODE and died.
        // Re-attach our subclass whenever it is missing.
        if (g_gameHwnd && IsWindow(g_gameHwnd)) {
            WNDPROC cur = (WNDPROC)GetWindowLongPtr(g_gameHwnd, GWLP_WNDPROC);
            if (cur && cur != GameProc) {
                g_oldProc = (WNDPROC)SetWindowLongPtr(g_gameHwnd, GWLP_WNDPROC,
                                                      (LONG_PTR)GameProc);
                LOG("watch: subclass restored (was %08X)\n", (DWORD)cur);
            }
        }

        // F11 polling and the first-run auto-fullscreen belong to the loader's
        // fullscreen module now (they must work without this mod too).

        // The game destroys/recreates its main window when it changes display
        // mode.  Losing the subclass there used to kill every hotkey for good.
        if (g_gameHwnd && !IsWindow(g_gameHwnd)) g_gameHwnd = 0;
        // An owned window is destroyed together with its owner, so the strip has
        // to be rebuilt after the game recreates its main window.
        if (g_btnHwnd && !IsWindow(g_btnHwnd)) {
            LOG("btn: window died with its owner, recreating\n");
            g_btnHwnd = 0;
            InterlockedExchange(&g_btnShown, 0);
            g_seenCtor = 0;
        }
        if (!g_btnHwnd && g_gameHwnd && (tick % 10) == 0)
            CreateThread(NULL, 0, BtnThread, NULL, 0, NULL);
        if (!g_gameHwnd && (tick % 3) == 0) {
            EnumWindows(EnumCb, (LPARAM)GetCurrentProcessId());
            if (g_gameHwnd) {
                g_oldProc = (WNDPROC)SetWindowLongPtr(g_gameHwnd, GWLP_WNDPROC,
                                                      (LONG_PTR)GameProc);
                LOG("re-attached game window %08X (old proc %08X)\n",
                    (DWORD)g_gameHwnd, (DWORD)g_oldProc);
                SetTimer(g_gameHwnd, TIMER_FIX, 800, NULL);
                MoveOverlay();
            }
        }

        // The engine's own fullscreen bytes used to be zeroed here every tick.
        // That is no longer needed - the DirectDraw implementation hooks refuse
        // any real mode switch - and writing into the DDInterface of a freshly
        // rebuilt object (it gets recreated on every fullscreen transition) was
        // corrupting memory: the game exited silently ~20s after leaving
        // fullscreen with nothing in the log and no crash dump.

        // Window normalisation and desktop healing moved to the loader's
        // fullscreen watchdog (they must run without this mod too).

        LONG sc = g_scanCount;
        if (sc != lastScan) {
            lastScan = sc;
            LOG("scan #%d -> maxFishId+1 = %d (capacity %d)\n",
                (int)sc, (int)g_maxSeen, TANK_MAX);
        }
        LONG cur = g_drawCount;
        if (cur != last) { last = cur; idle = 0; } else idle++;
        // Fish Setup draws its rows through DrawName; 2 s of silence means the
        // player left that screen.  The window used to be only 600 ms, so the
        // strip vanished whenever the game paused for a beat.
        // The strip belongs to Fish Setup only.  It must stay on top there (so
        // paging works in fullscreen too), but it must never appear over the
        // aquarium itself - clicking << there would rebuild a screen that does
        // not exist, which is exactly the old 0x48F942 crash.
        // It also must not hover over other applications: when the game is not
        // the foreground app the strip is hidden outright, so it can never be
        // "always on top of everything".
        // No foreground test any more: the strip is owned by the game window, so
        // Windows clips it together with the game.  Hiding it whenever another
        // application got focus was the "cover-up" the player rightly disliked.
        // The engine stops painting while it is not the foreground app, so the
        // "time since Fish Setup last drew" counter ran out the moment the
        // player clicked another window: the strip hid itself and looked as if
        // it had been minimised.  Hold the counter while the game is inactive.
        // An owned window is clipped together with its owner, so it still can
        // never appear on top of another application.
        if (!GameIsForeground() && !FsFull()) idle = 0;
        // Instant visibility from the game's own state: WinFishApp::mSimFishScreen
        // is non-NULL exactly while the Fish Setup screen exists --
        // RemoveSimFishScreen nulls it the moment the player leaves (verified in
        // the decompiled source).  This is the game's own "screen alive" signal:
        //  * show: while sim != 0, even if the game pauses drawing for a beat
        //    (the old flicker bug -- no more 2 s silence window needed)
        //  * hide: sim == 0 with a short ~240 ms grace that only covers a
        //    synchronous RebuildScreen gap (remove + recreate in one frame)
        // Offsets verified against the LIVE exes: SwitchToSimFishScreen stores
        // the new screen with `mov [esi+0x948], eax` (CN 0x4B5A10) and
        // `mov [esi+0x828], eax` (EN 0x54C060).
        DWORD sim = 0;
        const DWORD offSim = g_en ? 0x828 : 0x948;
        if (g_app) {
            __try { sim = *(volatile DWORD*)(g_app + offSim); }
            __except (EXCEPTION_EXECUTE_HANDLER) { sim = 0; }
        }
        // ctor grace: OnCtor instant-shows the strip, but the game assigns
        // mSimFishScreen a few instructions AFTER the ctor hook returns.  The
        // log caught the race: show -> hidden -> shown (strip flashed on
        // entry).  Trust the ctor event for 800 ms so the poll cannot undo it
        // before the slot is written.
        DWORD sinceCtor = (DWORD)(GetTickCount() - (DWORD)g_ctorAt);
        int want = (((idle < 2 || sim || sinceCtor < 800)) && g_seenCtor)
                   && g_btnHwnd;
        if (want != (int)g_btnShown) {
            InterlockedExchange(&g_btnShown, want);
            if (g_btnHwnd) {
                // Drop the topmost bit while it is invisible: a hidden window
                // cannot cover anything, and the flag must not linger.
                if (!want) DropStripTopmost();
                ShowWindow(g_btnHwnd, want ? SW_SHOWNOACTIVATE : SW_HIDE);
                LOG("button %s\n", want ? "shown" : "hidden");
            }
        }
        // Re-assert the strip twice a second.  Fullscreen: the game keeps calling
        // SetWindowPos on its own window and pushes the strip down the z-order.
        // Windowed: clicking the game window raises it above the strip (both are
        // ordinary top-level windows), which used to make the pager disappear.
        if (g_btnShown && g_btnHwnd) {
            MoveOverlay();
            ApplyStripZOrder();
            InvalidateRect(g_btnHwnd, NULL, FALSE);
        }
    }
    return 0;
}

static BOOL CALLBACK EnumCb(HWND h, LPARAM lp) {
    DWORD pid; GetWindowThreadProcessId(h, &pid);
    if (pid == (DWORD)lp && IsWindowVisible(h) && GetParent(h) == NULL) {
        char cls[64]; GetClassNameA(h, cls, 64);
        LOG("enum window: cls=%s h=%08X\n", cls, (DWORD)h);
        g_gameHwnd = h; return FALSE;
    }
    return TRUE;
}

static void InitOnce() {
    LOG("InitOnce begin\n");
    // 2026-11-20 SPLIT: name table now owned by the standalone ChineseInput mod.
    // (desktop save moved to the loader's fullscreen module)
    EnumWindows(EnumCb, (LPARAM)GetCurrentProcessId());
    LOG("game hwnd=%08X\n", (DWORD)g_gameHwnd);
    if (g_gameHwnd) {
        g_oldProc = (WNDPROC)SetWindowLongPtr(g_gameHwnd, GWLP_WNDPROC, (LONG_PTR)GameProc);
        LOG("subclass old=%08X\n", (DWORD)g_oldProc);
        RECT cr; GetClientRect(g_gameHwnd, &cr);
        LOG("client=%dx%d  screen=%dx%d\n", (int)cr.right, (int)cr.bottom,
            GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
        // If the game came up in its own fullscreen layout (borderless window
        // bigger than the 640x480 art), snap it back to a normal window once -
        // otherwise the tank is a small square in the top-left corner.
        RECT wr; GetWindowRect(g_gameHwnd, &wr);
        LONG st = GetWindowLongA(g_gameHwnd, GWL_STYLE);
        if ((st & WS_POPUP) && (wr.right - wr.left) > 800) {
            LOG("window: borderless %dx%d at start -> normal 640x480 window\n",
                (int)(wr.right - wr.left), (int)(wr.bottom - wr.top));
            SetWindowLongA(g_gameHwnd, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
            SetWindowPos(g_gameHwnd, NULL, 80, 60, 640 + 16, 480 + 39,
                         SWP_FRAMECHANGED | SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }
    // The strip (and every RegisterHotKey on it) must live on a thread that
    // keeps pumping messages for the whole session.  Creating it here was a bug:
    // this function also runs on the short-lived start-up worker, and a window
    // is destroyed with the thread that created it - which is why the pager kept
    // vanishing in fullscreen and the keys went dead.
    CreateThread(NULL, 0, BtnThread, NULL, 0, NULL);
    CreateThread(NULL, 0, BtnWatch, NULL, 0, NULL);
    if (g_gameHwnd) SetTimer(g_gameHwnd, TIMER_FIX, 800, NULL);
    LOG("InitOnce done\n");
}

// ================= install hooks =================
// Patch only when the original bytes match what we reverse-engineered, so a
// mismatched game build can never get half-patched into a crash.
static void SafePatch5(DWORD va, const BYTE* expect, void* target, DWORD* resumeAfter) {
    BYTE* p = (BYTE*)va;
    if (memcmp(p, expect, 5) != 0) {
        LOG("PATCH SKIP @%08X: got %02X %02X %02X %02X %02X\n", va,
            p[0], p[1], p[2], p[3], p[4]);
        return;
    }
    DWORD old;
    VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old);
    p[0] = 0xE9;
    *(DWORD*)(p + 1) = (DWORD)target - (va + 5);
    VirtualProtect(p, 5, old, &old);
    if (resumeAfter) *resumeAfter = va + 5;
    LOG("PATCH OK   @%08X -> %08X\n", va, (DWORD)target);
}

static void SafePatch6(DWORD va, const BYTE* expect, void* target, DWORD resumeVa) {
    BYTE* p = (BYTE*)va;
    if (memcmp(p, expect, 6) != 0) {
        LOG("PATCH6 SKIP @%08X\n", va);
        return;
    }
    DWORD old;
    VirtualProtect(p, 6, PAGE_EXECUTE_READWRITE, &old);
    p[0] = 0xE9;
    *(DWORD*)(p + 1) = (DWORD)target - (va + 5);
    p[5] = 0x90;
    VirtualProtect(p, 6, old, &old);
    (void)resumeVa;   // resume target is stored by the caller where needed
    LOG("PATCH6 OK  @%08X -> %08X\n", va, (DWORD)target);
}

// WinFishApp::Init, byte for byte:
//   4BE21D  test al,al                    ; "may we be fullscreen?"
//   4BE21F  je   windowed_path
//   4BE221  cmp  byte [esi+95Eh], bl      ; engine flag, always set in this build
//   4BE227  je   windowed_path
//   4BE229  mov  byte [esi+367h], 1       ; mIsFullscreen = 1
//   4BE230  mov  byte [esi+369h], 1
//   4BE237  jmp  +0C
//   4BE239  mov  byte [esi+367h], bl      ; mIsFullscreen = 0  (windowed)
// Redirecting 4BE229 straight to the windowed store makes the engine start
// windowed without ever touching the display mode - the entire fullscreen
// fight (640x480x16, black screen, desktop stuck low) disappears at the root.

static void InstallHooks() {
    g_base = (DWORD)GetModuleHandleA(NULL);
    g_delta = (int)g_base - 0x400000;
    LOG("base=%08X delta=%d\n", g_base, g_delta);

    PickProfile();

    static const BYTE e_filter_cn[] = { 0x83, 0xF9, 0x13, 0x77, 0x28 };
    static const BYTE e_filter_en[] = { 0x83, 0xF9, 0x13, 0x77, 0x25 };
    static const BYTE e_pagelim[] = { 0x83, 0x7D, 0x08, 0x14, 0x7D };
    static const BYTE e_btnid_cn[] = { 0x8B, 0x4D, 0x08, 0x50, 0x51 };
    static const BYTE e_btnid_en[] = { 0x8B, 0x55, 0x08, 0x51, 0x52 };
    static const BYTE e_ctor_cn[]  = { 0x8B, 0xF1, 0x89, 0x75, 0x8C };
    static const BYTE e_ctor_en[]  = { 0x8B, 0xF1, 0x89, 0x75, 0xA8 };
    static const BYTE e_entry[]    = { 0x55, 0x8B, 0xEC, 0x83, 0xEC };
    static const BYTE e_ids_cn[]   = { 0x8B, 0x80, 0xC4, 0x00, 0x00, 0x00 };
    static const BYTE e_ids_en[]   = { 0x8B, 0x82, 0xAC, 0x00, 0x00, 0x00 };
    // epilogue: pop edi / pop esi / xor ecx,ebp / pop ebx      (Chinese)
    static const BYTE e_res_cn[]   = { 0x5F, 0x5E, 0x33, 0xCD, 0x5B };
    // ...and mov ecx,[ebp-4] / pop edi / xor ecx,ebp           (English)
    static const BYTE e_res_en[]   = { 0x8B, 0x4D, 0xFC, 0x5F, 0x33 };
    static const BYTE e_draw[]     = { 0x55, 0x8B, 0xEC, 0x6A, 0xFF };

    g_f_resume = ADP(A.filterResume);
    g_f_ja     = ADP(A.filterJa);
    SafePatch5(ADP(A.filter), g_en ? e_filter_en : e_filter_cn,
               (void*)FilterHook, NULL);

    g_to28 = ADP(A.to28);
    g_to52 = ADP(A.to52);
    g_to4b = ADP(A.to4b);
    SafePatch5(ADP(A.pagelim), e_pagelim, (void*)PageLimitHook, NULL);
    if (g_en) {
        SafePatch5(ADP(A.btnid), e_btnid_en, (void*)ButtonIdHookEN, NULL);
    } else {
        SafePatch5(ADP(A.btnid), e_btnid_cn, (void*)ButtonIdHook, NULL);
    }

    g_c_resume = ADP(A.ctorResume);
    if (g_en) {
        SafePatch5(ADP(A.ctor), e_ctor_en, (void*)CtorHookEN, NULL);
    } else {
        SafePatch5(ADP(A.ctor), e_ctor_cn, (void*)CtorHook, NULL);
    }

    g_entry_resume = ADP(A.entryResume);
    if (g_en) {
        SafePatch5(ADP(A.entry), e_entry, (void*)EntryHookEN, NULL);
    } else {
        SafePatch5(ADP(A.entry), e_entry, (void*)EntryHook, NULL);
    }

    g_ids_resume = ADP(A.idsResume);
    if (g_en) {
        SafePatch6(ADP(A.ids), e_ids_en, (void*)IdScanHookEN, ADP(A.idsResume));
    } else {
        SafePatch6(ADP(A.ids), e_ids_cn, (void*)IdScanHook, ADP(A.idsResume));
    }

    // Chinese: patch the EPILOGUE (0x49F582), never 0x49F57C -- the `je` at
    // 0x49F575 targets 0x49F57F and a 6-byte patch there shredded it.
    // English: same story one instruction earlier; 0x53A961 is the common
    // landing point of both the "free slot found" and the "no free slot" path.
    if (g_en) {
        SafePatch5(ADP(A.res), e_res_en, (void*)ResultHookEN, &g_res_resume);
        // The 5 patched bytes end in the middle of `xor ecx,ebp`; the resume
        // point is the `pop esi` right after it, i.e. site+6.
        g_res_resume = ADP(A.res + 6);
    } else {
        SafePatch5(ADP(A.res), e_res_cn, (void*)ResultHook, &g_res_resume);
    }

    g_d_resume = ADP(A.drawResume);
    SafePatch5(ADP(A.draw), e_draw, (void*)DrawTickHook, NULL);

    // 2026-11-20 SPLIT: the entire name system (DrawName/DrawFish hooks and the
    // four "je -> NOP" name-draw fixes) now belongs to the standalone
    // ChineseInput mod at 0x40C930 / 0x40CF00 / 0x40D11E / 0x40E59E /
    // 0x40FA9E / 0x4100AF.  This mod deliberately leaves those bytes alone so
    // the two mods never write the same code address or the same name table.

    // The entire fullscreen takeover (exe patches, DirectDraw veto layer,
    // user32/win32u display-change blocks, window clamps, F11, desktop heal)
    // lives in the mod loader now and runs before any mod loads.

    LOG("hooks installed. capacity=%d, pages=%d\n", TANK_MAX, g_maxPage);
}

// ================= startup environment fixes =================
// The "run this program in 640x480" compatibility shim was the only reason the
// game's own exclusive fullscreen ever worked.  Now that the mod switches modes
// itself, that shim would pin the whole session to 640x480 (and make the window
// restart at that size), so drop just that token and keep everything else.

// The game starts in whatever ScreenMode it saved last time; 1 means its own
// exclusive DirectDraw fullscreen, which hides the pager and cannot be left.
// Written before the game reads its config so every launch starts windowed.

static DWORD WINAPI Worker(LPVOID) {
    Sleep(300);
    // 2026-11-20 SPLIT: name table now owned by the standalone ChineseInput mod.
    // Bring the mod up as soon as the game window exists.  Waiting for the fish
    // screen (the old behaviour) meant F11 did nothing on the menu and in the
    // options dialog, where switching modes is exactly what a player tries.
    for (int i = 0; i < 120 && !g_init; i++) {
        EnumWindows(EnumCb, (LPARAM)GetCurrentProcessId());
        if (g_gameHwnd) {
            InterlockedExchange(&g_init, 1);
            InitOnce();
            break;
        }
        Sleep(100);
    }
    LOG("READY. Fish Setup: << >> buttons, PageUp/PageDown or mouse wheel.\n");
    LOG("READY. Fullscreen is owned by the mod loader (F11 / Alt+Enter).\n");
    return 0;
}

// Crash tracer: log any unhandled exception's address (module-relative)
static long __stdcall CrashFilter(EXCEPTION_POINTERS* ep) {
    if (ep && ep->ExceptionRecord) {
        DWORD ea = (DWORD)(uintptr_t)ep->ExceptionRecord->ExceptionAddress;
        LOG("CRASH code=%08X addr=%08X (exe+%08X) tid=%lu\n",
            ep->ExceptionRecord->ExceptionCode, ea,
            (unsigned)(ea - 0x400000u), GetCurrentThreadId());
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
// VEH crash tracer: additive (SetUnhandledExceptionFilter can be replaced by
// other modules), logs the first N access violations with faulting address.
static volatile LONG g_vehLogged = 0;
static HMODULE g_selfMod = NULL;
static long __stdcall VectCrash(EXCEPTION_POINTERS* ep) {
    if (ep && ep->ExceptionRecord && g_vehLogged < 24) {
        DWORD code = ep->ExceptionRecord->ExceptionCode;
        if (code == 0xC0000005 || code == 0xC00000FD || code == 0xC0000409) {
            InterlockedIncrement(&g_vehLogged);
            DWORD ea = (DWORD)(uintptr_t)ep->ExceptionRecord->ExceptionAddress;
            DWORD fa = (ep->ExceptionRecord->NumberParameters >= 2)
                     ? (DWORD)(uintptr_t)ep->ExceptionRecord->ExceptionInformation[1] : 0;
            DWORD eip = (ep->ContextRecord) ? ep->ContextRecord->Eip : 0;
            DWORD self = (DWORD)(uintptr_t)g_selfMod;
            LOG("VEH code=%08X ip=%08X fault=%08X self=%08X self+%08X n=%ld\n",
                code, eip, fa, self,
                (self && eip >= self && eip < self + 0x200000) ? (eip - self) : 0xFFFFFFFFu,
                g_vehLogged);
        }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

BOOL APIENTRY DllMain(HMODULE h, DWORD reason, LPVOID) {    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        // Crash tracer: log any unhandled exception's address (module-relative)
        g_selfMod = h;
        SetUnhandledExceptionFilter(CrashFilter);
        AddVectoredExceptionHandler(0, VectCrash);
        // Remember our own folder (where mod.dll lives) so mod data files stay
        // with the mod no matter which subfolder of mods\ it is installed in.
        if (!g_modDir[0]) {
            GetModuleFileNameA(h, g_modDir, MAX_PATH);
            char* m = strrchr(g_modDir, '\\');
            if (m) *(m + 1) = 0;
        }
        LoadConfig();
        GetModuleFileNameA(NULL, g_logpath, MAX_PATH);
        char* s = strrchr(g_logpath, '\\'); if (s) *(s + 1) = 0;
        strcat_s(g_logpath, MAX_PATH, "logs");
        CreateDirectoryA(g_logpath, NULL);          // keep all logs under logs
        // One log file per launch, named by local time, e.g.
        // logs\tankmod_20261120_125400.txt  -- old runs are never overwritten.
        {
            SYSTEMTIME t; GetLocalTime(&t);
            char stamp[64];
            sprintf_s(stamp, sizeof(stamp), "\\tankmod_%04d%02d%02d_%02d%02d%02d.txt",
                      t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
            strcat_s(g_logpath, MAX_PATH, stamp);
        }

        // (DPI awareness, compat-shim removal, ScreenMode registry, desktop
        // heal and desktop restore all moved to the loader's fullscreen module,
        // which runs before any mod and without depending on one.)
        BindFsApi();
        LOG("=== tankmod (paging + capacity) start ===\n");
        InstallHooks();
        CreateThread(NULL, 0, Worker, NULL, 0, NULL);
    }
    return TRUE;
}
