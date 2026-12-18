// ==WindhawkMod==
// @id              metrology-start-menu
// @name            Metrology Start Menu
// @description     Replaces the Windows 11 Start menu with a Windows 10 style one: tile groups, four tile sizes, drag and drop, live tiles
// @version         0.5.2
// @author          Madelena
// @license         MIT
// @include         StartMenuExperienceHost.exe
// @architecture    x86-64
// @compilerOptions -lole32 -loleaut32 -lruntimeobject -lshell32 -luuid -lgdi32 -lpowrprof -luser32 -lshlwapi -lwinhttp
// ==/WindhawkMod==

// =============================================================================
// METROLOGY START MENU
// =============================================================================
// Windhawk mod that hides Start's own content and builds a Windows 10 style
// Start inside StartMenuExperienceHost: a rail, an All apps list, tile groups.

#include <windhawk_utils.h>

#include <powrprof.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shobjidl.h>
#include <winhttp.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdarg>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#undef GetCurrentTime
#undef GetObject

#include <winrt/Windows.ApplicationModel.DataTransfer.h>
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Data.Xml.Dom.h>
#include <winrt/Windows.Devices.Input.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.Numerics.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.System.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.Input.h>
#include <winrt/Windows.UI.Text.h>
#include <winrt/Windows.UI.ViewManagement.h>
#include <winrt/Windows.UI.Xaml.Controls.Primitives.h>
#include <winrt/Windows.UI.Xaml.Controls.h>
#include <winrt/Windows.UI.Composition.h>
#include <winrt/Windows.UI.Xaml.Hosting.h>
#include <winrt/Windows.UI.Xaml.Input.h>
#include <winrt/Windows.UI.Xaml.Media.Animation.h>
#include <winrt/Windows.UI.Xaml.Media.Imaging.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include <winrt/Windows.UI.Xaml.h>
#include <winrt/Windows.UI.h>
#include <winrt/base.h>

using namespace winrt::Windows::UI::Xaml;
namespace wf = winrt::Windows::Foundation;
namespace wj = winrt::Windows::Data::Json;
namespace wui = winrt::Windows::UI;
namespace xc = winrt::Windows::UI::Xaml::Controls;
namespace xm = winrt::Windows::UI::Xaml::Media;
namespace xi = winrt::Windows::UI::Xaml::Input;
namespace dt = winrt::Windows::ApplicationModel::DataTransfer;
namespace wx = winrt::Windows::Data::Xml::Dom;
namespace xa = winrt::Windows::UI::Xaml::Media::Animation;



// =============================================================================
// CONSTANTS AND STATE
// =============================================================================
// Sizes follow Windows 10: a 48px small tile on a 52px grid, 6 cells a group.

constexpr wchar_t kRootName[] = L"Win10StartTilesRoot";
constexpr wchar_t kIconFont[] = L"Segoe Fluent Icons,Segoe MDL2 Assets";
constexpr double kCell = 52;
constexpr int kGroupCells = 6;
constexpr double kGroupWidth = kCell * kGroupCells;
constexpr double kRailWidth = 48;
constexpr double kListWidth = 280;
constexpr double kStartHeight = 680;
constexpr int kIconPx = 48;

// Tile sizes in cells, indexed by Tile::size.
constexpr int kSpanCols[] = {1, 2, 4, 4};  // Small, Medium, Wide, Large
constexpr int kSpanRows[] = {1, 2, 2, 4};
constexpr wchar_t const* kSizeNames[] = {L"Small", L"Medium", L"Wide",
                                         L"Large"};

struct AppEntry {
    std::wstring name;
    std::wstring id;  // AppsFolder parsing name, launched as shell:AppsFolder\id
    int w = 0, h = 0;
    std::vector<uint8_t> bgra;  // premultiplied, top-down
};

// An id starting with "rss:" is a feed tile; anything else is an AppsFolder id.
// Row and col are the top-left cell, -1 until ArrangeTiles places the tile.
struct Tile {
    std::wstring id;
    int size = 1;
    bool live = true;
    int row = -1;
    int col = -1;
};

struct Group {
    std::wstring name;
    int column = 0;
    std::vector<Tile> tiles;
};

struct Layout {
    int columns = 2;
    std::vector<Group> groups;
};

// What is being dragged; the DataPackage carries text only to satisfy XAML,
// since reading it back is async and the UI thread cannot block on it.
struct DragState {
    enum Kind { None, App, TileItem, GroupItem } kind = None;
    std::wstring appId;
    int group = -1;
    int tile = -1;
    // Where the pointer holds the dragged tile, from its top-left; an app row
    // has no tile yet, so it holds a Medium tile by the middle.
    double grabX = kCell;
    double grabY = kCell;
};

std::atomic<bool> g_unloading{false};
std::thread g_worker;

// Apps enumerated on the worker, waiting for the UI thread to pick them up.
std::mutex g_pendingMutex;
std::shared_ptr<std::vector<AppEntry>> g_pendingApps;

// UI thread only.
bool g_injected = false;
Layout g_layout;
DragState g_drag;
std::vector<AppEntry> g_apps;
std::map<std::wstring, xm::Imaging::WriteableBitmap> g_icons;
std::map<std::wstring, std::wstring> g_names;
std::vector<std::pair<winrt::weak_ref<UIElement>, Visibility>> g_hidden;
winrt::weak_ref<xc::Panel> g_frameRoot;
wui::Core::CoreDispatcher g_dispatcher{nullptr};
bool g_dark = true;
// Tint drawn over the composition blur in RenderBackdrop; null when the
// composition blur failed and the root fell back to XAML acrylic.
xc::Grid g_tintLayer{nullptr};
wui::ViewManagement::UISettings g_uiSettings{nullptr};
winrt::event_token g_colorToken{};
winrt::event_token g_activatedToken{};
xc::Grid g_root{nullptr};
xc::StackPanel g_appList{nullptr};
xc::ScrollViewer g_appScroll{nullptr};
xc::Grid g_jumpOverlay{nullptr};
xc::StackPanel g_tileColumns{nullptr};
std::map<wchar_t, FrameworkElement> g_letterHeaders;
std::wstring g_filter;


void RenderTiles();
void RenderAppList();
void UpdateBadges();



// =============================================================================
// TILE PLACEMENT
// =============================================================================
// Places tiles on a group's grid of cells, kGroupCells wide, as Windows 10 did.


// CELL STEPPER
// Steps a tile size to its alignment: Small tiles sit on any cell, larger ones
// on every other cell, so they stay in Windows 10's 2x2 blocks.
int CellStep(int size) {
    return size == 0 ? 1 : 2;
}


// TILE COLLISION CHECKER
// Checks whether two placed tiles cover a common cell.
bool TilesCollide(Tile const& a, Tile const& b) {
    return a.col < b.col + kSpanCols[b.size] && b.col < a.col + kSpanCols[a.size] &&
           a.row < b.row + kSpanRows[b.size] && b.row < a.row + kSpanRows[a.size];
}


// TILE ARRANGER
// Arranges a group's tiles on its cells as Windows 10 did:
// - `anchor` (an index, or -1) keeps its cell and pushes tiles it covers down
// - unplaced tiles take the first free cell
// - empty two-row bands close up
void ArrangeTiles(std::vector<Tile>& tiles, int anchor) {
    auto placed = [](Tile const& t) { return t.row >= 0 && t.col >= 0; };
    // Settling tiles in row-major order lets a pushed tile push those below.
    std::vector<int> order;
    for (int i = 0; i < (int)tiles.size(); i++) {
        if (i != anchor || !placed(tiles[i])) order.push_back(i);
    }
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        Tile const& x = tiles[a];
        Tile const& y = tiles[b];
        if (placed(x) != placed(y)) return placed(x);
        return placed(x) && (x.row != y.row ? x.row < y.row : x.col < y.col);
    });
    if (anchor >= 0 && anchor < (int)tiles.size() && placed(tiles[anchor])) {
        order.insert(order.begin(), anchor);
    }

    std::vector<int> done;
    auto fits = [&](Tile const& t) {
        if (t.col + kSpanCols[t.size] > kGroupCells) return false;
        for (int j : done) {
            if (TilesCollide(t, tiles[j])) return false;
        }
        return true;
    };
    for (int i : order) {
        Tile& t = tiles[i];
        int step = CellStep(t.size);
        if (placed(t)) {
            t.col = std::clamp(t.col, 0, kGroupCells - kSpanCols[t.size]);
            t.col -= t.col % step;
            t.row -= t.row % step;
            while (!fits(t)) t.row += step;
        } else {
            // Scans row-major for the first free cell; always ends, since
            // rows below every tile are empty.
            bool found = false;
            for (int r = 0; !found; r += step) {
                for (int c = 0; !found && c + kSpanCols[t.size] <= kGroupCells;
                     c += step) {
                    t.row = r;
                    t.col = c;
                    found = fits(t);
                }
            }
        }
        done.push_back(i);
    }

    // Closing up empty bands is what lands a drop below the group on its
    // next row; two rows at a time keeps larger tiles on their blocks.
    int bottom = 0;
    for (auto const& t : tiles) bottom = std::max(bottom, t.row + kSpanRows[t.size]);
    for (int band = 0; band < bottom;) {
        bool empty = std::none_of(tiles.begin(), tiles.end(), [&](Tile const& t) {
            return t.row < band + 2 && t.row + kSpanRows[t.size] > band;
        });
        if (!empty) {
            band += 2;
            continue;
        }
        for (auto& t : tiles) {
            if (t.row >= band + 2) t.row -= 2;
        }
        bottom -= 2;
    }
}


// GROUP ROW COUNTER
// Counts the rows of cells a group's tiles reach down to.
int GroupRows(std::vector<Tile> const& tiles) {
    int rows = 0;
    for (auto const& t : tiles) rows = std::max(rows, t.row + kSpanRows[t.size]);
    return rows;
}


// TILE APPENDER
// Appends a tile to the end of a group, at the left of a new row below all
// of its tiles, as a new pin goes.
void AppendTile(std::vector<Tile>& tiles, Tile t) {
    // An even row keeps a Medium or larger tile on its 2x2 block.
    int rows = GroupRows(tiles);
    t.row = rows + rows % 2;
    t.col = 0;
    tiles.push_back(std::move(t));
}



// =============================================================================
// LOGGING AND PERSISTENCE
// =============================================================================
// A log file in %TEMP% and the layout JSON in %LOCALAPPDATA%.


// FILE LOGGER
// Logs a printf-style line to Windhawk and appends it to
// %TEMP%\metrology-start-menu.log, which survives when no Windhawk log viewer is open.
void Log(const wchar_t* format, ...) {
    wchar_t line[2048];
    va_list args;
    va_start(args, format);
    _vsnwprintf_s(line, _TRUNCATE, format, args);
    va_end(args);
    Wh_Log(L"%s", line);

    static std::mutex fileMutex;
    std::lock_guard lock(fileMutex);
    wchar_t path[MAX_PATH];
    if (!GetTempPathW(MAX_PATH, path)) {
        return;
    }
    wcscat_s(path, L"metrology-start-menu.log");
    HANDLE h = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr,
                           OPEN_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        return;
    }
    std::string utf8 = winrt::to_string(line) + "\n";
    DWORD written;
    WriteFile(h, utf8.data(), (DWORD)utf8.size(), &written, nullptr);
    CloseHandle(h);
}


// LAYOUT PATH BUILDER
// Builds the layout file's path, creating its folder on the way.
std::wstring LayoutPath() {
    wchar_t base[MAX_PATH];
    GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH);
    std::wstring dir = std::wstring(base) + L"\\MetrologyStartMenu";
    // Adopts the folder used before the rename from "Windows 10 Start Tiles".
    MoveFileW((std::wstring(base) + L"\\Windows10StartTiles").c_str(), dir.c_str());
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir + L"\\layout.json";
}


// LAYOUT SAVER
// Saves g_layout as JSON, dropping empty groups first as Windows 10 did, and
// arranging each group so new or overlapping tiles get cells (ArrangeTiles).
void SaveLayout() {
    auto& groups = g_layout.groups;
    groups.erase(std::remove_if(groups.begin(), groups.end(),
                                [](Group const& g) { return g.tiles.empty(); }),
                 groups.end());
    for (auto& g : groups) {
        ArrangeTiles(g.tiles, -1);
    }

    wj::JsonObject root;
    root.SetNamedValue(L"version", wj::JsonValue::CreateNumberValue(1));
    root.SetNamedValue(L"columns",
                       wj::JsonValue::CreateNumberValue(g_layout.columns));
    wj::JsonArray jgroups;
    for (auto const& g : groups) {
        wj::JsonObject jg;
        jg.SetNamedValue(L"name", wj::JsonValue::CreateStringValue(g.name));
        jg.SetNamedValue(L"column", wj::JsonValue::CreateNumberValue(g.column));
        wj::JsonArray jtiles;
        for (auto const& t : g.tiles) {
            wj::JsonObject jt;
            jt.SetNamedValue(L"id", wj::JsonValue::CreateStringValue(t.id));
            jt.SetNamedValue(L"size", wj::JsonValue::CreateNumberValue(t.size));
            jt.SetNamedValue(L"live", wj::JsonValue::CreateBooleanValue(t.live));
            jt.SetNamedValue(L"row", wj::JsonValue::CreateNumberValue(t.row));
            jt.SetNamedValue(L"col", wj::JsonValue::CreateNumberValue(t.col));
            jtiles.Append(jt);
        }
        jg.SetNamedValue(L"tiles", jtiles);
        jgroups.Append(jg);
    }
    root.SetNamedValue(L"groups", jgroups);

    std::string utf8 = winrt::to_string(root.Stringify());
    HANDLE h = CreateFileW(LayoutPath().c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        Log(L"[layout] save failed: %u", GetLastError());
        return;
    }
    DWORD written;
    WriteFile(h, utf8.data(), (DWORD)utf8.size(), &written, nullptr);
    CloseHandle(h);
}


// LAYOUT LOADER
// Loads the layout file into g_layout, returning false when there is none
// or it does not parse; a layout from before tiles had cells is flowed in
// order and saved.
bool LoadLayout() {
    HANDLE h = CreateFileW(LayoutPath().c_str(), GENERIC_READ, FILE_SHARE_READ,
                           nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        return false;
    }
    std::string utf8(GetFileSize(h, nullptr), '\0');
    DWORD read = 0;
    ReadFile(h, utf8.data(), (DWORD)utf8.size(), &read, nullptr);
    CloseHandle(h);

    wj::JsonObject root{nullptr};
    if (!wj::JsonObject::TryParse(winrt::to_hstring(utf8), root)) {
        Log(L"[layout] layout.json does not parse, starting fresh");
        return false;
    }
    Layout layout;
    layout.columns = std::clamp(
        (int)root.GetNamedNumber(L"columns", 2), 1, 4);
    bool unplaced = false;
    for (auto const& gv : root.GetNamedArray(L"groups", wj::JsonArray())) {
        auto jg = gv.GetObject();
        Group g;
        g.name = jg.GetNamedString(L"name", L"");
        g.column = (int)jg.GetNamedNumber(L"column", 0);
        for (auto const& tv : jg.GetNamedArray(L"tiles", wj::JsonArray())) {
            auto jt = tv.GetObject();
            Tile t{std::wstring(jt.GetNamedString(L"id", L"")),
                   std::clamp((int)jt.GetNamedNumber(L"size", 1), 0, 3),
                   jt.GetNamedBoolean(L"live", true),
                   (int)jt.GetNamedNumber(L"row", -1),
                   (int)jt.GetNamedNumber(L"col", -1)};
            unplaced |= t.row < 0 || t.col < 0;
            g.tiles.push_back(std::move(t));
        }
        ArrangeTiles(g.tiles, -1);
        layout.groups.push_back(std::move(g));
    }
    g_layout = std::move(layout);
    if (unplaced) {
        SaveLayout();
        Log(L"[layout] gave cells to tiles saved without them");
    }
    return true;
}


// LAYOUT SEEDER
// Seeds a first layout from well-known apps that are installed, falling back
// to the first apps alphabetically.
void SeedLayout() {
    static constexpr wchar_t const* kPreferred[] = {
        L"MSEdge",
        L"Microsoft.Windows.Explorer",
        L"58272BurakKSE.WinoMailPreview_mhdqskaa8n2sj!App",
        L"Microsoft.WindowsCalculator_8wekyb3d8bbwe!App",
        L"windows.immersivecontrolpanel_cw5n1h2txyewy!microsoft.windows.immersivecontrolpanel",
        L"Microsoft.WindowsNotepad_8wekyb3d8bbwe!App",
        L"Microsoft.Windows.Photos_8wekyb3d8bbwe!App",
    };
    Group g{L"Life at a glance", 0, {}};
    for (auto id : kPreferred) {
        if (g_names.count(id)) {
            g.tiles.push_back({id, g.tiles.empty() ? 2 : 1, true});
        }
    }
    for (size_t i = 0; g.tiles.size() < 6 && i < g_apps.size(); i++) {
        g.tiles.push_back({g_apps[i].id, 1, true});
    }
    g_layout = Layout{};
    g_layout.groups.push_back(std::move(g));
    SaveLayout();
    Log(L"[layout] seeded %zu tiles", g_layout.groups[0].tiles.size());
}



// =============================================================================
// APPS AND ACTIONS
// =============================================================================
// Enumerates shell:AppsFolder and launches apps and system actions.


// APP ENUMERATOR
// Enumerates every app in shell:AppsFolder with its name, id and a 48px
// icon, sorted by name; runs on the worker thread.
std::vector<AppEntry> EnumerateApps() {
    std::vector<AppEntry> apps;
    winrt::com_ptr<IShellItem> folder;
    winrt::com_ptr<IEnumShellItems> items;
    if (FAILED(SHGetKnownFolderItem(FOLDERID_AppsFolder, KF_FLAG_DEFAULT,
                                    nullptr, IID_PPV_ARGS(folder.put()))) ||
        FAILED(folder->BindToHandler(nullptr, BHID_EnumItems,
                                     IID_PPV_ARGS(items.put())))) {
        Log(L"[apps] cannot open AppsFolder");
        return apps;
    }

    HDC dc = GetDC(nullptr);
    for (;;) {
        winrt::com_ptr<IShellItem> item;
        if (g_unloading || items->Next(1, item.put(), nullptr) != S_OK) {
            break;
        }
        AppEntry app;
        PWSTR str = nullptr;
        if (SUCCEEDED(item->GetDisplayName(SIGDN_NORMALDISPLAY, &str))) {
            app.name = str;
            CoTaskMemFree(str);
        }
        if (SUCCEEDED(item->GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &str))) {
            app.id = str;
            CoTaskMemFree(str);
        }
        HBITMAP hbm = nullptr;
        if (auto factory = item.try_as<IShellItemImageFactory>();
            factory && SUCCEEDED(factory->GetImage({kIconPx, kIconPx},
                                                   SIIGBF_ICONONLY, &hbm))) {
            BITMAP bm{};
            GetObjectW(hbm, sizeof(bm), &bm);
            BITMAPINFO bi{};
            bi.bmiHeader = {sizeof(BITMAPINFOHEADER), bm.bmWidth,
                            -bm.bmHeight, 1, 32, BI_RGB};
            app.w = bm.bmWidth;
            app.h = bm.bmHeight;
            app.bgra.resize((size_t)app.w * app.h * 4);
            GetDIBits(dc, hbm, 0, app.h, app.bgra.data(), &bi, DIB_RGB_COLORS);
            DeleteObject(hbm);

            // XAML wants premultiplied alpha; an icon with no alpha at all
            // is opaque rather than invisible.
            bool hasAlpha = false;
            for (size_t i = 3; i < app.bgra.size(); i += 4) {
                hasAlpha |= app.bgra[i] != 0;
            }
            for (size_t i = 0; i < app.bgra.size(); i += 4) {
                uint8_t a = hasAlpha ? app.bgra[i + 3] : 255;
                for (int c = 0; c < 3; c++) {
                    app.bgra[i + c] = (uint8_t)(app.bgra[i + c] * a / 255);
                }
                app.bgra[i + 3] = a;
            }
        }
        if (!app.name.empty() && !app.id.empty()) {
            apps.push_back(std::move(app));
        }
    }
    ReleaseDC(nullptr, dc);

    std::sort(apps.begin(), apps.end(), [](auto const& a, auto const& b) {
        return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0;
    });
    return apps;
}


// APP LAUNCHER
// Launches an AppsFolder id, or any other shell target given with a scheme.
void Launch(std::wstring const& target) {
    std::wstring t = target.find(L':') != std::wstring::npos &&
                             target.find(L"!") == std::wstring::npos
                         ? target
                         : L"shell:AppsFolder\\" + target;
    auto res = (INT_PTR)ShellExecuteW(nullptr, L"open", t.c_str(), nullptr,
                                      nullptr, SW_SHOWNORMAL);
    if (res <= 32) {
        Log(L"[launch] %s failed: %d", t.c_str(), (int)res);
    }
}


// COMMAND RUNNER
// Runs a system command such as shutdown.exe without a console window.
void RunCommand(wchar_t const* exe, wchar_t const* args) {
    ShellExecuteW(nullptr, L"open", exe, args, nullptr, SW_HIDE);
}


// LETTER MAPPER
// Maps an app name to its All apps section letter, '#' for non-letters.
wchar_t LetterOf(std::wstring const& name) {
    wchar_t c = name.empty() ? L'#' : (wchar_t)towupper(name[0]);
    return (c >= L'A' && c <= L'Z') ? c : L'#';
}



// =============================================================================
// LIVE DATA
// =============================================================================
// Worker side of live tiles: reads the notification database and RSS feeds
// into a snapshot the UI thread picks up (ApplyPendingLive).

// One element of an adaptive tile binding, as far as this mod renders them.
struct LiveNode {
    enum Kind { Text, Image, Group, Subgroup } kind = Text;
    std::wstring text, style, src;
    int maxLines = 0;
    bool wrap = false;
    double weight = 1;
    std::vector<LiveNode> children;
};

struct LiveBinding {
    std::wstring background, peek;
    int overlay = 20;  // hint-overlay, percent darkening over the background
    bool brandName = true, brandLogo = true;  // from the branding attribute
    size_t payloadHash = 0;  // of the whole notification, for LiveFingerprint
    std::vector<LiveNode> nodes;
};

struct LiveToast {
    std::wstring title, body, image;
    int64_t arrival = 0;
};

struct AppLive {
    std::array<std::vector<LiveBinding>, 4> tiles;  // queue per tile size
    std::wstring badge;
    std::vector<LiveToast> toasts;
};

struct FeedItem {
    std::wstring title, link, image;
};

struct Feed {
    std::wstring title;
    std::vector<FeedItem> items;
    ULONGLONG fetched = 0;
};

struct LiveSnapshot {
    std::map<std::wstring, AppLive> apps;
    std::map<std::wstring, Feed> feeds;
};

constexpr int kTileQueueMax = 5;
constexpr int kToastsMax = 3;
constexpr ULONGLONG kFeedRefreshMs = 15 * 60 * 1000;

std::mutex g_liveMutex;
std::shared_ptr<LiveSnapshot> g_pendingLive;
// Feed URLs the UI currently shows, published by RenderTiles.
std::vector<std::wstring> g_feedUrls;


// TEMPLATE SIZER
// Sizes a tile binding template to a Tile::size index, or -1 for templates
// this mod does not render; covers adaptive and legacy names.
int TemplateSize(std::wstring const& t) {
    if (t == L"TileSmall" || t.starts_with(L"TileSquare71x71")) return 0;
    if (t == L"TileMedium" || t.starts_with(L"TileSquare150x150")) return 1;
    if (t == L"TileWide" || t.starts_with(L"TileWide310x150")) return 2;
    if (t == L"TileLarge" || t.starts_with(L"TileSquare310x310")) return 3;
    return -1;
}


// ATTRIBUTE READER
// Reads an XML attribute, empty when missing.
std::wstring Attr(wx::IXmlNode const& node, wchar_t const* name) {
    if (auto el = node.try_as<wx::XmlElement>()) {
        return std::wstring(el.GetAttribute(name));
    }
    return {};
}


// LIVE NODE PARSER
// Parses the text, image, group and subgroup children of `parent` into
// `out`, routing background and peek images onto `binding`.
void ParseLiveNodes(wx::IXmlNode const& parent, LiveBinding& binding,
                    std::vector<LiveNode>& out, bool legacyImageIsBackground) {
    for (auto const& child : parent.ChildNodes()) {
        if (child.NodeType() != wx::NodeType::ElementNode) {
            continue;
        }
        std::wstring tag(child.NodeName());
        LiveNode node;
        if (tag == L"text") {
            node.kind = LiveNode::Text;
            node.text = child.InnerText();
            node.style = Attr(child, L"hint-style");
            node.wrap = Attr(child, L"hint-wrap") == L"true";
            node.maxLines = _wtoi(Attr(child, L"hint-maxLines").c_str());
        } else if (tag == L"image") {
            auto placement = Attr(child, L"placement");
            auto src = Attr(child, L"src");
            if (placement == L"background" ||
                (placement.empty() && legacyImageIsBackground &&
                 binding.background.empty())) {
                binding.background = src;
                auto ov = Attr(child, L"hint-overlay");
                if (!ov.empty()) binding.overlay = _wtoi(ov.c_str());
                continue;
            }
            if (placement == L"peek") {
                binding.peek = src;
                continue;
            }
            node.kind = LiveNode::Image;
            node.src = src;
        } else if (tag == L"group" || tag == L"subgroup") {
            node.kind = tag == L"group" ? LiveNode::Group : LiveNode::Subgroup;
            auto w = Attr(child, L"hint-weight");
            node.weight = w.empty() ? 1 : std::max(1, _wtoi(w.c_str()));
            ParseLiveNodes(child, binding, node.children, false);
        } else {
            continue;
        }
        out.push_back(std::move(node));
    }
}


// TILE PAYLOAD PARSER
// Parses a tile notification's XML, adding one binding per size it has to
// `live`'s queues.
void ParseTilePayload(std::wstring const& xml, AppLive& live) {
    wx::XmlDocument doc;
    doc.LoadXml(xml);
    size_t hash = std::hash<std::wstring>{}(xml);
    for (auto const& b : doc.GetElementsByTagName(L"binding")) {
        auto tmpl = Attr(b, L"template");
        int size = TemplateSize(tmpl);
        if (size < 0 || live.tiles[size].size() >= kTileQueueMax) {
            continue;
        }
        // Legacy image templates have no placement; their image is the tile.
        bool legacyBg = tmpl.find(L"Image") != std::wstring::npos &&
                        tmpl.find(L"Peek") == std::wstring::npos;
        LiveBinding binding;
        binding.payloadHash = hash;
        // The binding's branding overrides the visual's, and absent or
        // unknown values show both name and logo.
        auto branding = Attr(b, L"branding");
        if (branding.empty() && b.ParentNode()) {
            branding = Attr(b.ParentNode(), L"branding");
        }
        binding.brandName = branding != L"none" && branding != L"logo";
        binding.brandLogo = branding != L"none" && branding != L"name";
        ParseLiveNodes(b, binding, binding.nodes, legacyBg);
        if (tmpl.find(L"Peek") != std::wstring::npos &&
            binding.peek.empty() && !binding.background.empty()) {
            std::swap(binding.peek, binding.background);
        }
        live.tiles[size].push_back(std::move(binding));
    }
}


// TOAST PAYLOAD PARSER
// Parses a toast's XML into its first two texts and a hero or inline image.
LiveToast ParseToastPayload(std::wstring const& xml, int64_t arrival) {
    LiveToast toast;
    toast.arrival = arrival;
    wx::XmlDocument doc;
    doc.LoadXml(xml);
    int n = 0;
    for (auto const& t : doc.GetElementsByTagName(L"text")) {
        (n++ == 0 ? toast.title : toast.body) += std::wstring(t.InnerText());
        if (n >= 2) break;
    }
    for (auto const& img : doc.GetElementsByTagName(L"image")) {
        auto placement = Attr(img, L"placement");
        if (placement != L"appLogoOverride") {
            toast.image = Attr(img, L"src");
            break;
        }
    }
    return toast;
}


// NOTIFICATION READER
// Reads live tile, badge and toast rows from wpndatabase.db through Windows'
// own winsqlite3.dll, newest first, into `out`; returns false on failure.
bool ReadNotifications(std::map<std::wstring, AppLive>& out) {
    using open_t = int(__cdecl*)(const char*, void**, int, const char*);
    using prepare_t = int(__cdecl*)(void*, const char*, int, void**,
                                    const char**);
    using step_t = int(__cdecl*)(void*);
    using text_t = const unsigned char*(__cdecl*)(void*, int);
    using int64_t_ = int64_t(__cdecl*)(void*, int);
    using close_t = int(__cdecl*)(void*);
    static HMODULE lib = LoadLibraryExW(L"winsqlite3.dll", nullptr,
                                        LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!lib) {
        return false;
    }
    static auto open = (open_t)GetProcAddress(lib, "sqlite3_open_v2");
    static auto prepare = (prepare_t)GetProcAddress(lib, "sqlite3_prepare_v2");
    static auto step = (step_t)GetProcAddress(lib, "sqlite3_step");
    static auto text = (text_t)GetProcAddress(lib, "sqlite3_column_text");
    static auto int64 = (int64_t_)GetProcAddress(lib, "sqlite3_column_int64");
    static auto finalize = (close_t)GetProcAddress(lib, "sqlite3_finalize");
    static auto close = (close_t)GetProcAddress(lib, "sqlite3_close");
    if (!open || !prepare || !step || !text || !int64 || !finalize || !close) {
        return false;
    }

    wchar_t base[MAX_PATH];
    GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH);
    std::string path = winrt::to_string(
        std::wstring(base) + L"\\Microsoft\\Windows\\Notifications\\wpndatabase.db");
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    uint64_t now = ((uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    // Times are FILETIMEs; 0 means the row never expires.
    std::string sql =
        "SELECT h.PrimaryId, n.Type, CAST(n.Payload AS TEXT), n.ArrivalTime "
        "FROM Notification n JOIN NotificationHandler h "
        "ON n.HandlerId = h.RecordId "
        "WHERE n.Type IN ('tile', 'badge', 'toast') "
        "AND (n.ExpiryTime IS NULL OR n.ExpiryTime = 0 OR n.ExpiryTime > " +
        std::to_string(now) + ") ORDER BY n.ArrivalTime DESC";

    void* db = nullptr;
    void* stmt = nullptr;
    constexpr int kReadOnly = 0x1, kRow = 100, kDone = 101;
    bool ok = open(path.c_str(), &db, kReadOnly, nullptr) == 0 &&
              prepare(db, sql.c_str(), -1, &stmt, nullptr) == 0;
    int rc = 0;
    while (ok && (rc = step(stmt)) == kRow) {
        auto col = [&](int i) {
            auto p = (const char*)text(stmt, i);
            return p ? winrt::to_hstring(p) : winrt::hstring();
        };
        std::wstring id(col(0)), type(col(1));
        winrt::hstring payload = col(2);
        auto& live = out[id];
        try {
            if (type == L"tile") {
                ParseTilePayload(std::wstring(payload), live);
            } else if (type == L"badge" && live.badge.empty()) {
                wx::XmlDocument doc;
                doc.LoadXml(payload);
                live.badge = std::wstring(doc.DocumentElement().GetAttribute(L"value"));
            } else if (type == L"toast" && live.toasts.size() < kToastsMax) {
                live.toasts.push_back(
                    ParseToastPayload(std::wstring(payload), int64(stmt, 3)));
            }
        } catch (...) {
            // A payload the XML parser rejects is skipped, not fatal.
        }
    }
    // A step that stops short, such as on a busy database, is a partial read.
    if (ok && rc != kDone) {
        ok = false;
    }
    if (!ok) {
        Log(L"[live] database query failed (step %d)", rc);
    }
    if (stmt) finalize(stmt);
    if (db) close(db);
    return ok;
}


// HTTP GETTER
// Gets a URL's body over WinHTTP, following redirects; empty on failure.
std::string HttpGet(std::wstring const& url) {
    URL_COMPONENTS uc{sizeof(uc)};
    wchar_t host[256], path[2048];
    uc.lpszHostName = host;
    uc.dwHostNameLength = ARRAYSIZE(host);
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = ARRAYSIZE(path);
    wchar_t extra[2048];
    uc.lpszExtraInfo = extra;
    uc.dwExtraInfoLength = ARRAYSIZE(extra);
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &uc)) {
        return {};
    }
    std::wstring object = std::wstring(path) + extra;
    std::string body;
    HINTERNET s = WinHttpOpen(L"MetrologyStartMenu/" WH_MOD_VERSION,
                              WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                              WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    HINTERNET c = s ? WinHttpConnect(s, host, uc.nPort, 0) : nullptr;
    HINTERNET r = c ? WinHttpOpenRequest(
                          c, L"GET", object.c_str(), nullptr, WINHTTP_NO_REFERER,
                          WINHTTP_DEFAULT_ACCEPT_TYPES,
                          uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE
                                                              : 0)
                    : nullptr;
    if (r && WinHttpSendRequest(r, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(r, nullptr)) {
        DWORD avail = 0;
        while (WinHttpQueryDataAvailable(r, &avail) && avail &&
               body.size() < 4 * 1024 * 1024) {
            std::string chunk(avail, '\0');
            DWORD read = 0;
            WinHttpReadData(r, chunk.data(), avail, &read);
            body.append(chunk.data(), read);
        }
    }
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    if (s) WinHttpCloseHandle(s);
    return body;
}


// CHILD TEXT FINDER
// Finds the first child element with the given local name and returns its
// text, or the named attribute's value when `attr` is given.
std::wstring ChildValue(wx::IXmlNode const& parent, wchar_t const* local,
                        wchar_t const* attr = nullptr) {
    for (auto const& c : parent.ChildNodes()) {
        if (c.NodeType() != wx::NodeType::ElementNode) continue;
        auto name = std::wstring(c.NodeName());
        auto colon = name.find(L':');
        if (colon != std::wstring::npos) name = name.substr(colon + 1);
        if (name != local) continue;
        if (!attr) return std::wstring(c.InnerText());
        auto v = Attr(c, attr);
        if (!v.empty()) return v;
    }
    return {};
}


// FEED FETCHER
// Fetches and parses an RSS or Atom feed into its title and newest 5 items;
// the returned feed has no items when either step fails.
Feed FetchFeed(std::wstring const& url) {
    Feed feed;
    feed.fetched = GetTickCount64();
    std::string body = HttpGet(url);
    if (body.empty()) {
        Log(L"[rss] %s: no response", url.c_str());
        return feed;
    }
    try {
        wx::XmlDocument doc;
        wx::XmlLoadSettings settings;
        settings.ProhibitDtd(false);
        settings.ResolveExternals(false);
        doc.LoadXml(winrt::to_hstring(body), settings);
        auto root = doc.DocumentElement();
        bool atom = std::wstring(root.NodeName()).ends_with(L"feed");
        wx::IXmlNode channel = atom ? root : nullptr;
        if (!atom) {
            for (auto const& c : root.ChildNodes()) {
                if (std::wstring(c.NodeName()) == L"channel") channel = c;
            }
        }
        if (!channel) channel = root;
        feed.title = ChildValue(channel, L"title");
        for (auto const& c : channel.ChildNodes()) {
            auto name = std::wstring(c.NodeName());
            if (name != L"item" && name != L"entry") continue;
            FeedItem item;
            item.title = ChildValue(c, L"title");
            item.link = atom ? ChildValue(c, L"link", L"href")
                             : ChildValue(c, L"link");
            item.image = ChildValue(c, L"thumbnail", L"url");
            if (item.image.empty()) item.image = ChildValue(c, L"content", L"url");
            if (item.image.empty()) item.image = ChildValue(c, L"enclosure", L"url");
            feed.items.push_back(std::move(item));
            if (feed.items.size() >= 5) break;
        }
        Log(L"[rss] %s: %zu items", url.c_str(), feed.items.size());
    } catch (winrt::hresult_error const& e) {
        Log(L"[rss] %s: parse failed %08X", url.c_str(), e.code().value);
    }
    return feed;
}


// LIVE FINGERPRINTER
// Fingerprints a snapshot cheaply, so an unchanged poll does not redraw the
// tiles; ApplyPendingLive leaves out badges to spot a badge-only change.
std::wstring LiveFingerprint(LiveSnapshot const& snap, bool withBadges) {
    std::wstring sig;
    for (auto const& [id, a] : snap.apps) {
        sig += id + L"|" + (withBadges ? a.badge : L"") + L"|";
        // Content, not queue length, since a full queue stays full when an
        // app posts a new notification.
        for (auto const& q : a.tiles) {
            for (auto const& b : q) sig += std::to_wstring(b.payloadHash) + L",";
            sig += L";";
        }
        for (auto const& t : a.toasts) sig += std::to_wstring(t.arrival) + L",";
    }
    for (auto const& [url, f] : snap.feeds) {
        sig += url + L"|" + std::to_wstring(f.items.size()) +
               (f.items.empty() ? L"" : f.items[0].title);
    }
    return sig;
}


// LIVE DATA POLLER
// Polls notifications and due feeds once, keeping the last data for any read
// that fails, and hands a snapshot to the UI thread when anything changed.
void PollLiveData(LiveSnapshot& last, std::string& lastSignature) {
    auto snap = std::make_shared<LiveSnapshot>();
    // An empty snapshot would turn every live tile static until the next poll.
    if (!ReadNotifications(snap->apps)) {
        snap->apps = last.apps;
        Log(L"[live] keeping the last %zu apps' live data", snap->apps.size());
    }

    std::vector<std::wstring> urls;
    {
        std::lock_guard lock(g_liveMutex);
        urls = g_feedUrls;
    }
    for (auto const& url : urls) {
        auto it = last.feeds.find(url);
        bool due = it == last.feeds.end() ||
                   GetTickCount64() - it->second.fetched > kFeedRefreshMs;
        Feed feed = due ? FetchFeed(url) : it->second;
        // A failed refresh keeps the old headlines until the next one is due.
        if (due && feed.items.empty() && it != last.feeds.end() &&
            !it->second.items.empty()) {
            Log(L"[live] %s: refresh failed, keeping %zu old items", url.c_str(),
                it->second.items.size());
            feed.title = it->second.title;
            feed.items = it->second.items;
        }
        snap->feeds[url] = std::move(feed);
    }

    std::string signature = winrt::to_string(LiveFingerprint(*snap, true));
    last = *snap;
    if (signature == lastSignature) {
        return;
    }
    lastSignature = signature;
    std::lock_guard lock(g_liveMutex);
    g_pendingLive = snap;
}


// =============================================================================
// XAML HELPERS
// =============================================================================
// Small builders shared by the rail, the list and the tiles.


// BRUSH MAKER
// Makes a solid brush from ARGB components.
xm::SolidColorBrush Brush(uint8_t a, uint8_t r, uint8_t g, uint8_t b) {
    return xm::SolidColorBrush(wui::ColorHelper::FromArgb(a, r, g, b));
}


// ICON MAKER
// Makes a Fluent icon glyph at the given size.
xc::FontIcon Glyph(wchar_t const* glyph, double size = 16) {
    xc::FontIcon icon;
    icon.FontFamily(xm::FontFamily(kIconFont));
    icon.Glyph(glyph);
    icon.FontSize(size);
    return icon;
}


// APP IMAGE MAKER
// Makes an Image showing the app's icon, empty until icons have loaded.
xc::Image AppImage(std::wstring const& id, double size) {
    xc::Image img;
    img.Width(size);
    img.Height(size);
    if (auto it = g_icons.find(id); it != g_icons.end()) {
        img.Source(it->second);
    }
    return img;
}


// HOVER BRUSH MAKER
// Makes the hover highlight for the current theme: light on dark, dark on
// light.
xm::SolidColorBrush HoverBrush() {
    return g_dark ? Brush(0x33, 0xFF, 0xFF, 0xFF) : Brush(0x1A, 0, 0, 0);
}


// HOVER HIGHLIGHTER
// Highlights an element's background while the pointer is over it.
void AddHover(xc::Panel const& el, xm::Brush const& normal) {
    el.Background(normal);
    el.PointerEntered([](wf::IInspectable const& s, xi::PointerRoutedEventArgs const&) {
        s.as<xc::Panel>().Background(HoverBrush());
    });
    el.PointerExited([normal](wf::IInspectable const& s,
                              xi::PointerRoutedEventArgs const&) {
        s.as<xc::Panel>().Background(normal);
    });
}


// TILT ADDER
// Adds Windows 10's press tilt: the tile tips away from where it is pressed
// and springs back on release.
// Tilts the composition visual, not a XAML Projection: XAML hit-tests
// through a Projection, so the pointer seemed to move and started a drag.
void AddTilt(xc::Grid const& el) {
    namespace wfn = winrt::Windows::Foundation::Numerics;
    el.PointerPressed([](wf::IInspectable const& s,
                         xi::PointerRoutedEventArgs const& e) {
        auto fe = s.as<FrameworkElement>();
        auto pos = e.GetCurrentPoint(fe).Position();
        float w = (float)std::max(1.0, fe.ActualWidth());
        float h = (float)std::max(1.0, fe.ActualHeight());
        // Small tiles tip further than large ones, as in Windows 10.
        float maxDeg = std::clamp(480.0f / std::max(w, h), 2.0f, 10.0f);
        float ry = (pos.X - w / 2) / (w / 2) * maxDeg * 0.0174533f;
        float rx = -(pos.Y - h / 2) / (h / 2) * maxDeg * 0.0174533f;
        wfn::float4x4 perspective = wfn::float4x4::identity();
        perspective.m34 = -1.0f / 800;
        wfn::float3 center{w / 2, h / 2, 0};
        // Built by hand: the MinGW numerics headers declare the rotation and
        // scale helpers without defining them. Row-vector convention.
        float cx = cosf(rx), sx = sinf(rx), cy = cosf(ry), sy = sinf(ry);
        wfn::float4x4 rotX{1, 0, 0, 0, 0, cx, sx, 0, 0, -sx, cx, 0, 0, 0, 0, 1};
        wfn::float4x4 rotY{cy, 0, -sy, 0, 0, 1, 0, 0, sy, 0, cy, 0, 0, 0, 0, 1};
        wfn::float4x4 scale{0.97f, 0, 0, 0, 0, 0.97f, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        auto m = wfn::make_float4x4_translation(-center) * rotX * rotY * scale *
                 perspective * wfn::make_float4x4_translation(center);
        Hosting::ElementCompositionPreview::GetElementVisual(fe).TransformMatrix(m);
    });
    auto reset = [](wf::IInspectable const& s, auto&&) {
        Hosting::ElementCompositionPreview::GetElementVisual(s.as<UIElement>())
            .TransformMatrix(wfn::float4x4::identity());
    };
    el.PointerReleased(reset);
    el.PointerExited(reset);
    el.PointerCaptureLost(reset);
    el.PointerCanceled(reset);
}


// RENDER SCHEDULER
// Schedules RenderTiles after the current event finishes, so a drop handler
// never tears down the element that raised it.
void ScheduleRender() {
    if (g_dispatcher) {
        g_dispatcher.RunAsync(wui::Core::CoreDispatcherPriority::Low, [] {
            if (!g_unloading && g_injected) {
                RenderTiles();
            }
        });
    }
}


// True from a drag's start until XAML reports it finished, during which
// tiles are not rebuilt: rebuilding destroys the drag's source element, and
// a drag whose source is gone never ends.
bool g_dragActive = false;
bool g_renderPending = false;
ULONGLONG g_dragStartTick = 0;
// One per group column, rebuilt by RenderTiles and shown only during a drag.
std::vector<winrt::weak_ref<xc::Grid>> g_newGroupZones;
// One per group, rebuilt by RenderTiles: its canvas, and its tile elements
// in the order of Group::tiles with the cells they were laid out in.
struct GroupView {
    winrt::weak_ref<xc::Canvas> canvas;
    std::vector<winrt::weak_ref<FrameworkElement>> tiles;
    std::vector<std::pair<int, int>> cells;
    // Per tile, the offset SlideTile last sent it to and the storyboard it
    // reuses to get there.
    std::vector<std::pair<double, double>> offsets;
    std::vector<xa::Storyboard> slides;
    int rows = 0;
};
std::vector<GroupView> g_groupViews;
// The group and cell the drop preview shows; group -1 when there is none.
int g_previewGroup = -1;
int g_previewRow = -1;
int g_previewCol = -1;

void ClearDropPreview(bool animate);


// NEW GROUP ZONE TOGGLER
// Toggles every new group zone's visibility in place, since rebuilding the
// tiles mid-drag would end the drag.
void ToggleNewGroupZones(bool show) {
    for (auto const& weak : g_newGroupZones) {
        if (auto zone = weak.get()) {
            zone.Visibility(show ? Visibility::Visible : Visibility::Collapsed);
        }
    }
}


// CANVAS ROW COUNTER
// Counts the rows a group canvas spans for `rows` rows of tiles: at least
// one, plus a spare two-row band while a tile or app is dragged, so a drop
// can land below the last row.
int CanvasRows(int rows) {
    bool spare = g_drag.kind == DragState::App || g_drag.kind == DragState::TileItem;
    return spare ? rows + 2 : std::max(rows, 1);
}


// GROUP CANVAS SIZER
// Sizes every group canvas to CanvasRows, in place, as a drag starts or ends.
void SizeGroupCanvases() {
    for (auto const& view : g_groupViews) {
        if (auto canvas = view.canvas.get()) {
            canvas.Height(CanvasRows(view.rows) * kCell);
        }
    }
}


// LAYOUT COMMITTER
// Commits a layout change: saves it and redraws the tiles, or, during a
// drag, marks them to redraw once the drag ends.
void Commit() {
    SaveLayout();
    if (g_dragActive) {
        g_renderPending = true;
    } else {
        ScheduleRender();
    }
}


// DRAG FINISHER
// Finishes a drag, dropped, cancelled or timed out: clears its state and the
// drop preview, hides the new group zones and spare bands, and runs any
// redraw it held back.
void FinishDrag(wchar_t const* how) {
    Log(L"[drag] finished: %s", how);
    g_drag = {};
    g_dragActive = false;
    // A pending redraw replaces the tiles anyway; sliding them back first
    // would flash the old layout.
    ClearDropPreview(!g_renderPending);
    ToggleNewGroupZones(false);
    if (g_renderPending) {
        g_renderPending = false;
        ScheduleRender();
    } else {
        SizeGroupCanvases();
    }
}


// DRAG ENABLER
// Enables dragging an element once the pointer has moved 12px while pressed;
// XAML's own CanDrag threshold is so small an ordinary click started drags.
void EnableDrag(UIElement const& el) {
    struct State {
        bool pressed = false;
        wf::Point start{};
    };
    auto st = std::make_shared<State>();
    el.PointerPressed([st](auto&&, xi::PointerRoutedEventArgs const& e) {
        auto pt = e.GetCurrentPoint(nullptr);
        st->pressed = pt.Properties().IsLeftButtonPressed() ||
                      e.Pointer().PointerDeviceType() !=
                          winrt::Windows::Devices::Input::PointerDeviceType::Mouse;
        st->start = pt.Position();
    });
    el.PointerMoved([st](wf::IInspectable const& s,
                         xi::PointerRoutedEventArgs const& e) {
        if (!st->pressed || g_dragActive) {
            return;
        }
        auto pt = e.GetCurrentPoint(nullptr);
        if (!pt.IsInContact()) {
            st->pressed = false;
            return;
        }
        float dx = pt.Position().X - st->start.X;
        float dy = pt.Position().Y - st->start.Y;
        if (dx * dx + dy * dy < 12 * 12) {
            return;
        }
        st->pressed = false;
        g_dragActive = true;
        g_dragStartTick = GetTickCount64();
        Log(L"[drag] started");
        ToggleNewGroupZones(true);
        auto op = s.as<UIElement>().StartDragAsync(pt);
        op.Completed([](auto&&, auto&&) {
            if (auto d = g_dispatcher) {
                d.RunAsync(wui::Core::CoreDispatcherPriority::Normal,
                           [] { FinishDrag(L"completed"); });
            }
        });
    });
    auto release = [st](auto&&, auto&&) { st->pressed = false; };
    el.PointerReleased(release);
    el.PointerCaptureLost(release);
    el.PointerCanceled(release);
}



// =============================================================================
// LEFT RAIL
// =============================================================================
// The narrow column of user, folder, settings and power buttons.


// RAIL BUTTON BUILDER
// Builds a 48px square rail button that runs `onClick`, or opens `menu`
// when one is given.
xc::Button RailButton(wchar_t const* glyph, wchar_t const* tip,
                      std::function<void()> onClick,
                      xc::MenuFlyout const& menu = nullptr) {
    xc::Button b;
    b.Content(Glyph(glyph));
    b.Width(kRailWidth);
    b.Height(kRailWidth);
    b.Background(Brush(0, 0, 0, 0));
    b.BorderThickness(ThicknessHelper::FromUniformLength(0));
    xc::ToolTipService::SetToolTip(b, winrt::box_value(tip));
    if (menu) {
        b.Flyout(menu);
    } else {
        b.Click([onClick](auto&&, auto&&) { onClick(); });
    }
    return b;
}


// MENU ITEM MAKER
// Makes a flyout item that runs `onClick`.
xc::MenuFlyoutItem MenuItem(wchar_t const* text, std::function<void()> onClick) {
    xc::MenuFlyoutItem item;
    item.Text(text);
    item.Click([onClick](auto&&, auto&&) { onClick(); });
    return item;
}


// THE RAIL BUILDER
// Builds the rail, with its buttons docked to the bottom as in Windows 10.
UIElement BuildRail() {
    xc::StackPanel rail;
    rail.VerticalAlignment(VerticalAlignment::Bottom);

    xc::MenuFlyout user;
    user.Items().Append(MenuItem(L"Lock", [] { LockWorkStation(); }));
    user.Items().Append(
        MenuItem(L"Sign out", [] { RunCommand(L"shutdown.exe", L"/l"); }));

    xc::MenuFlyout power;
    power.Items().Append(
        MenuItem(L"Sleep", [] { SetSuspendState(FALSE, FALSE, FALSE); }));
    power.Items().Append(MenuItem(
        L"Shut down", [] { RunCommand(L"shutdown.exe", L"/s /hybrid /t 0"); }));
    power.Items().Append(
        MenuItem(L"Restart", [] { RunCommand(L"shutdown.exe", L"/r /t 0"); }));

    auto add = [&](UIElement const& e) { rail.Children().Append(e); };
    add(RailButton(L"", L"Account", nullptr, user));
    add(RailButton(L"", L"Documents", [] { Launch(L"shell:Personal"); }));
    add(RailButton(L"", L"Pictures",
                   [] { Launch(L"shell:My Pictures"); }));
    add(RailButton(L"", L"Settings", [] { Launch(L"ms-settings:"); }));
    add(RailButton(L"", L"Power", nullptr, power));
    return rail;
}



// =============================================================================
// ALL APPS LIST
// =============================================================================
// The alphabetical app list with letter headers, a jump grid and a filter.


// JUMP OVERLAY TOGGLER
// Shows or hides the letter grid that jumps to a section of the list.
void ShowJumpOverlay(bool show) {
    if (g_jumpOverlay) {
        g_jumpOverlay.Visibility(show ? Visibility::Visible
                                      : Visibility::Collapsed);
    }
}


// LETTER JUMPER
// Scrolls the app list so the letter's header is at the top.
void JumpToLetter(wchar_t letter) {
    ShowJumpOverlay(false);
    auto it = g_letterHeaders.find(letter);
    if (it == g_letterHeaders.end() || !g_appScroll) {
        return;
    }
    auto pt = it->second.TransformToVisual(g_appList).TransformPoint({0, 0});
    g_appScroll.ChangeView(nullptr, wf::IReference<double>(pt.Y), nullptr);
}


// JUMP OVERLAY BUILDER
// Builds the letter grid, dimming letters with no apps.
xc::Grid BuildJumpOverlay() {
    xc::Grid overlay;
    overlay.Background(g_dark ? Brush(0xF0, 0x1F, 0x1F, 0x1F)
                              : Brush(0xF0, 0xE6, 0xE6, 0xE6));
    overlay.Visibility(Visibility::Collapsed);

    xc::VariableSizedWrapGrid letters;
    letters.Orientation(xc::Orientation::Horizontal);
    letters.ItemWidth(56);
    letters.ItemHeight(56);
    letters.MaximumRowsOrColumns(4);
    letters.HorizontalAlignment(HorizontalAlignment::Center);
    letters.VerticalAlignment(VerticalAlignment::Center);
    for (wchar_t c : std::wstring(L"#ABCDEFGHIJKLMNOPQRSTUVWXYZ")) {
        xc::Grid cell;
        xc::TextBlock t;
        t.Text(std::wstring(1, c));
        t.FontSize(20);
        t.HorizontalAlignment(HorizontalAlignment::Center);
        t.VerticalAlignment(VerticalAlignment::Center);
        bool has = g_letterHeaders.count(c) > 0;
        t.Opacity(has ? 1.0 : 0.3);
        cell.Children().Append(t);
        AddHover(cell, Brush(0, 0, 0, 0));
        if (has) {
            cell.Tapped([c](auto&&, auto&&) { JumpToLetter(c); });
        }
        letters.Children().Append(cell);
    }
    overlay.Children().Append(letters);
    overlay.Tapped([](auto&&, auto&&) { ShowJumpOverlay(false); });
    return overlay;
}


// APP ROW BUILDER
// Builds one app row: icon and name, tap to launch, drag to pin, and a
// right-click Pin to Start.
UIElement BuildAppRow(AppEntry const& app) {
    xc::Grid row;
    row.Height(40);
    row.Padding(ThicknessHelper::FromLengths(8, 0, 8, 0));
    auto c0 = xc::ColumnDefinition();
    c0.Width(GridLengthHelper::FromPixels(40));
    row.ColumnDefinitions().Append(c0);
    row.ColumnDefinitions().Append(xc::ColumnDefinition());

    auto img = AppImage(app.id, 28);
    img.HorizontalAlignment(HorizontalAlignment::Left);
    row.Children().Append(img);
    xc::TextBlock name;
    name.Text(app.name);
    name.VerticalAlignment(VerticalAlignment::Center);
    name.TextTrimming(TextTrimming::CharacterEllipsis);
    xc::Grid::SetColumn(name, 1);
    row.Children().Append(name);
    AddHover(row, Brush(0, 0, 0, 0));

    std::wstring id = app.id;
    row.Tapped([id](auto&&, auto&&) { Launch(id); });

    xc::MenuFlyout menu;
    menu.Items().Append(MenuItem(L"Pin to Start", [id] {
        if (g_layout.groups.empty()) {
            g_layout.groups.push_back({L"", 0, {}});
        }
        AppendTile(g_layout.groups[0].tiles, {id, 1, true});
        Commit();
    }));
    row.ContextFlyout(menu);

    EnableDrag(row);
    row.DragStarting([id](UIElement const&, DragStartingEventArgs const& e) {
        g_drag = {DragState::App, id, -1, -1};
        SizeGroupCanvases();
        e.Data().SetText(id);
        // Pinning copies, so AcceptDrag must answer Copy or XAML refuses the drop.
        e.AllowedOperations(dt::DataPackageOperation::Copy);
        e.Data().RequestedOperation(dt::DataPackageOperation::Copy);
    });
    return row;
}


// LETTER HEADER BUILDER
// Builds a section letter that opens the jump grid when tapped.
FrameworkElement BuildLetterHeader(wchar_t letter) {
    xc::Grid header;
    header.Height(40);
    header.Padding(ThicknessHelper::FromLengths(12, 0, 0, 0));
    xc::TextBlock t;
    t.Text(std::wstring(1, letter));
    t.FontSize(16);
    t.VerticalAlignment(VerticalAlignment::Center);
    header.Children().Append(t);
    AddHover(header, Brush(0, 0, 0, 0));
    header.Tapped([](auto&&, auto&&) { ShowJumpOverlay(true); });
    return header;
}


// THE APP LIST RENDERER
// Renders the app list for the current filter, with letter headers only
// when the list is not filtered.
void RenderAppList() {
    if (!g_appList) {
        return;
    }
    g_appList.Children().Clear();
    g_letterHeaders.clear();
    wchar_t current = 0;
    for (auto const& app : g_apps) {
        if (!g_filter.empty() &&
            !StrStrIW(app.name.c_str(), g_filter.c_str())) {
            continue;
        }
        wchar_t letter = LetterOf(app.name);
        if (g_filter.empty() && letter != current) {
            current = letter;
            auto header = BuildLetterHeader(letter);
            g_letterHeaders.emplace(letter, header);
            g_appList.Children().Append(header);
        }
        g_appList.Children().Append(BuildAppRow(app));
    }
}


// APP COLUMN BUILDER
// Builds the search box above the scrolling app list, with the jump grid
// layered over the list.
UIElement BuildAppColumn() {
    xc::Grid col;
    col.RowDefinitions().Append(xc::RowDefinition());
    col.RowDefinitions().GetAt(0).Height(GridLengthHelper::Auto());
    col.RowDefinitions().Append(xc::RowDefinition());

    xc::TextBox search;
    search.PlaceholderText(L"Type here to search");
    search.Margin(ThicknessHelper::FromUniformLength(8));
    search.TextChanged([](wf::IInspectable const& s, auto&&) {
        g_filter = std::wstring(s.as<xc::TextBox>().Text());
        RenderAppList();
    });
    search.KeyDown([](auto&&, xi::KeyRoutedEventArgs const& e) {
        if (e.Key() != winrt::Windows::System::VirtualKey::Enter) {
            return;
        }
        for (auto const& app : g_apps) {
            if (StrStrIW(app.name.c_str(), g_filter.c_str())) {
                Launch(app.id);
                break;
            }
        }
    });
    col.Children().Append(search);

    g_appList = xc::StackPanel();
    g_appScroll = xc::ScrollViewer();
    g_appScroll.Content(g_appList);
    xc::Grid::SetRow(g_appScroll, 1);
    col.Children().Append(g_appScroll);

    RenderAppList();
    g_jumpOverlay = BuildJumpOverlay();
    xc::Grid::SetRow(g_jumpOverlay, 1);
    col.Children().Append(g_jumpOverlay);
    return col;
}



// =============================================================================
// LIVE TILE FACES
// =============================================================================
// UI side of live tiles: builds the faces a tile flips between, and the timer
// that flips them with Windows 10's slide-up animation.

// One live tile's faces, shared with its tap handler so a feed tile opens the
// headline on screen.
struct FlipState {
    winrt::weak_ref<xc::Grid> host;
    std::vector<FrameworkElement> faces;
    std::vector<std::wstring> links;
    int current = 0;
    double height = 0;
    ULONGLONG next = 0;
    ULONGLONG flippedAt = 0;     // tick when sb began, to spot a frozen slide
    xa::Storyboard sb{nullptr};  // the last flip's slide, stopped by the next
};

// One tile's badge and the branding rows and unbranded content that must stay
// clear of it, kept so a badge can change in place while the faces stay up.
struct TileChrome {
    std::wstring id, name;
    int size = 1;
    bool live = false;
    winrt::weak_ref<xc::Grid> root;
    FrameworkElement badge{nullptr};
    std::wstring badgeValue;
    double badgeWidth = 0;
    std::vector<xc::Grid> rows;
    std::vector<xc::StackPanel> unbranded;  // content of branding="none" faces
};

LiveSnapshot g_live;
std::vector<std::shared_ptr<FlipState>> g_flips;
std::vector<std::shared_ptr<TileChrome>> g_chromes;
DispatcherTimer g_flipTimer{nullptr};


// LIVE APPLIER
// Applies a snapshot the worker published: badges alone change in place,
// anything else redraws the tiles now or, during a drag, once it ends.
void ApplyPendingLive() {
    std::shared_ptr<LiveSnapshot> snap;
    {
        std::lock_guard lock(g_liveMutex);
        snap.swap(g_pendingLive);
    }
    if (snap) {
        bool badgesOnly =
            LiveFingerprint(*snap, false) == LiveFingerprint(g_live, false);
        Log(L"[live] new snapshot: %zu apps, %zu feeds; %s",
            snap->apps.size(), snap->feeds.size(),
            badgesOnly ? L"updating badges" : L"redrawing tiles");
        g_live = std::move(*snap);
        if (badgesOnly) {
            UpdateBadges();
        } else if (g_dragActive) {
            // Rebuilding mid-drag destroys the drag source; FinishDrag redraws.
            g_renderPending = true;
        } else {
            RenderTiles();
        }
    }
}


// LIVE FINDER
// Finds the live data for a tile's app id, or nullptr.
AppLive const* FindLive(std::wstring const& id) {
    auto it = g_live.apps.find(id);
    return it == g_live.apps.end() ? nullptr : &it->second;
}


// LATEST TOAST FINDER
// Finds the newest toast for an app, also looking under other ids of the same
// package, since apps like Phone Link post toasts under per-feature ids.
LiveToast const* LatestToast(std::wstring const& id) {
    auto bang = id.find(L'!');
    std::wstring family = bang == std::wstring::npos ? id : id.substr(0, bang + 1);
    LiveToast const* best = nullptr;
    for (auto const& [key, live] : g_live.apps) {
        if (key != id && (bang == std::wstring::npos || !key.starts_with(family))) {
            continue;
        }
        for (auto const& t : live.toasts) {
            if (!best || t.arrival > best->arrival) best = &t;
        }
    }
    return best;
}


// URI IMAGE MAKER
// Makes an Image for a web or file URL; package-relative ms-appx and
// ms-appdata sources are not resolved yet and yield nullptr.
xc::Image UriImage(std::wstring const& src, xm::Stretch stretch) {
    if (!(src.starts_with(L"http") || src.starts_with(L"file:"))) {
        return nullptr;
    }
    try {
        xc::Image img;
        img.Source(xm::Imaging::BitmapImage(wf::Uri(src)));
        img.Stretch(stretch);
        return img;
    } catch (...) {
        return nullptr;
    }
}


// TEXT STYLER
// Styles a TextBlock from an adaptive hint-style such as "subtitleSubtle".
void StyleText(xc::TextBlock const& t, std::wstring style) {
    bool subtle = style.ends_with(L"Subtle");
    if (subtle) style.resize(style.size() - 6);
    if (style.ends_with(L"Numeral")) style.resize(style.size() - 7);
    struct S { wchar_t const* name; double size; bool semibold; };
    static constexpr S kStyles[] = {
        {L"caption", 12, false}, {L"body", 15, false},     {L"base", 15, true},
        {L"subtitle", 20, false}, {L"title", 24, false},   {L"subheader", 34, false},
        {L"header", 46, false},
    };
    double size = 12;
    for (auto const& s : kStyles) {
        if (style == s.name) {
            size = s.size;
            if (s.semibold) t.FontWeight(winrt::Windows::UI::Text::FontWeights::SemiBold());
        }
    }
    t.FontSize(size);
    t.Opacity(subtle ? 0.6 : 1.0);
}


// LIVE NODE RENDERER
// Renders adaptive nodes into `panel`: texts, inline images, and groups as
// weighted columns of subgroups.
void RenderLiveNodes(std::vector<LiveNode> const& nodes, xc::Panel const& panel) {
    for (auto const& n : nodes) {
        if (n.kind == LiveNode::Text) {
            xc::TextBlock t;
            t.Text(n.text);
            StyleText(t, n.style);
            t.TextWrapping(n.wrap ? TextWrapping::WrapWholeWords : TextWrapping::NoWrap);
            t.TextTrimming(TextTrimming::CharacterEllipsis);
            if (n.maxLines > 0) t.MaxLines(n.maxLines);
            panel.Children().Append(t);
        } else if (n.kind == LiveNode::Image) {
            if (auto img = UriImage(n.src, xm::Stretch::Uniform)) {
                img.MaxHeight(64);
                img.HorizontalAlignment(HorizontalAlignment::Left);
                panel.Children().Append(img);
            }
        } else if (n.kind == LiveNode::Group) {
            xc::Grid row;
            int col = 0;
            for (auto const& sub : n.children) {
                xc::ColumnDefinition cd;
                cd.Width(GridLengthHelper::FromValueAndType(sub.weight, GridUnitType::Star));
                row.ColumnDefinitions().Append(cd);
                xc::StackPanel stack;
                stack.Margin(ThicknessHelper::FromLengths(0, 0, 4, 0));
                RenderLiveNodes(sub.children, stack);
                xc::Grid::SetColumn(stack, col++);
                row.Children().Append(stack);
            }
            panel.Children().Append(row);
        }
    }
}


// A branding row on Medium and larger live tiles is this tall, sits this far
// above the tile's bottom, and ends in a small app logo this size.
constexpr double kBrandRow = 24;
constexpr double kBrandBottom = 4;
constexpr double kBrandLogo = 16;
// Bottom margin that keeps face content above that strip.
constexpr double kBrandRoom = kBrandBottom + kBrandRow + 2;


// BADGE ROOM RESERVER
// Reserves room for a badge `badgeWidth` wide, plus a gap, at the right of
// every branding row and above every unbranded content stack on a tile; 0
// gives them the full width and height.
void ReserveBadgeRoom(TileChrome& chrome, double badgeWidth) {
    chrome.badgeWidth = badgeWidth;
    double right = 8 + (badgeWidth > 0 ? badgeWidth + 4 : 0);
    for (auto const& row : chrome.rows) {
        row.Margin(ThicknessHelper::FromLengths(8, 0, right, kBrandBottom));
    }
    double bottom = badgeWidth > 0 ? kBrandRoom : 6;
    for (auto const& stack : chrome.unbranded) {
        stack.Margin(ThicknessHelper::FromLengths(8, 6, 8, bottom));
    }
}


// BRANDING ADDER
// Adds a branding row, the name then the small app icon or feed glyph at the
// bottom right (left of any badge), to `face` on Medium and larger tiles,
// registered with `chrome`.
void AddBranding(xc::Grid const& face, TileChrome& chrome, bool name, bool logo) {
    if (chrome.size == 0 || (!name && !logo)) {
        return;
    }
    xc::Grid row;
    row.VerticalAlignment(VerticalAlignment::Bottom);
    // A fixed height keeps the name at the same place with or without a logo.
    row.Height(kBrandRow);
    xc::ColumnDefinition nameCol, logoCol;
    nameCol.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    logoCol.Width(GridLengthHelper::Auto());
    row.ColumnDefinitions().Append(nameCol);
    row.ColumnDefinitions().Append(logoCol);
    if (logo) {
        FrameworkElement icon{nullptr};
        if (chrome.id.starts_with(L"rss:")) {
            xc::Grid box;
            box.Width(kBrandLogo);
            box.Height(kBrandLogo);
            auto g = Glyph(L"\uE774", 12);
            g.HorizontalAlignment(HorizontalAlignment::Center);
            g.VerticalAlignment(VerticalAlignment::Center);
            box.Children().Append(g);
            icon = box;
        } else {
            icon = AppImage(chrome.id, kBrandLogo);
        }
        icon.VerticalAlignment(VerticalAlignment::Center);
        icon.Margin(ThicknessHelper::FromLengths(name ? 8 : 0, 0, 0, 0));
        xc::Grid::SetColumn(icon, 1);
        row.Children().Append(icon);
    }
    if (name) {
        xc::TextBlock label;
        label.Text(chrome.name);
        label.FontSize(12);
        label.TextTrimming(TextTrimming::CharacterEllipsis);
        label.VerticalAlignment(VerticalAlignment::Center);
        row.Children().Append(label);
    }
    face.Children().Append(row);
    chrome.rows.push_back(row);
    ReserveBadgeRoom(chrome, chrome.badgeWidth);
}


// FACE FRAME MAKER
// Makes an empty face of the tile's size, with an optional background image
// darkened by `overlay` percent and a branding row along the bottom.
xc::Grid FaceFrame(std::wstring const& background, int overlay,
                   TileChrome& chrome, bool name, bool logo) {
    xc::Grid face;
    if (auto img = UriImage(background, xm::Stretch::UniformToFill)) {
        face.Children().Append(img);
        xc::Grid shade;
        shade.Background(Brush((uint8_t)(std::clamp(overlay, 0, 100) * 255 / 100), 0, 0, 0));
        face.Children().Append(shade);
    }
    AddBranding(face, chrome, name, logo);
    return face;
}


// CONTENT STACK MAKER
// Makes the padded stack that holds a face's text, leaving room for a
// branding row when the face has one.
xc::StackPanel ContentStack(bool roomForBranding) {
    xc::StackPanel stack;
    double bottom = roomForBranding ? kBrandRoom : 6;
    stack.Margin(ThicknessHelper::FromLengths(8, 6, 8, bottom));
    return stack;
}


// FACE BUILDER
// Builds the faces for one tile, in flip order: tile notifications for its
// size (each with its peek image first), else the icon and latest toast, else
// headlines for a feed tile. Empty means the tile stays static.
std::vector<FrameworkElement> BuildLiveFaces(Tile const& tile, TileChrome& chrome,
                                             FrameworkElement const& iconFace,
                                             std::vector<std::wstring>& links) {
    std::vector<FrameworkElement> faces;
    bool branded = tile.size != 0;

    if (tile.id.starts_with(L"rss:")) {
        auto it = g_live.feeds.find(tile.id.substr(4));
        if (it == g_live.feeds.end()) return faces;
        for (auto const& item : it->second.items) {
            auto face = FaceFrame(item.image, 45, chrome, true, true);
            auto stack = ContentStack(branded);
            xc::TextBlock t;
            t.Text(item.title);
            StyleText(t, tile.size == 3 ? L"subtitle" : L"base");
            t.TextWrapping(TextWrapping::WrapWholeWords);
            t.TextTrimming(TextTrimming::CharacterEllipsis);
            t.MaxLines(tile.size == 3 ? 6 : tile.size == 0 ? 0 : 3);
            stack.Children().Append(t);
            face.Children().Append(stack);
            faces.push_back(face);
            links.push_back(item.link);
        }
        return faces;
    }

    auto live = FindLive(tile.id);
    if (live && !live->tiles[tile.size].empty()) {
        for (auto const& b : live->tiles[tile.size]) {
            if (auto peek = UriImage(b.peek, xm::Stretch::UniformToFill)) {
                xc::Grid face;
                face.Children().Append(peek);
                faces.push_back(face);
            }
            auto face = FaceFrame(b.background, b.overlay, chrome,
                                  b.brandName, b.brandLogo);
            bool hasRow = branded && (b.brandName || b.brandLogo);
            auto stack = ContentStack(hasRow);
            // With no branding row, only a badge in that strip needs room.
            if (branded && !hasRow) {
                chrome.unbranded.push_back(stack);
                ReserveBadgeRoom(chrome, chrome.badgeWidth);
            }
            RenderLiveNodes(b.nodes, stack);
            face.Children().Append(stack);
            faces.push_back(face);
        }
        return faces;
    }

    auto toast = tile.size == 0 ? nullptr : LatestToast(tile.id);
    if (toast) {
        auto face = FaceFrame(L"", 0, chrome, true, true);
        auto stack = ContentStack(true);
        xc::TextBlock title;
        title.Text(toast->title);
        StyleText(title, L"base");
        title.TextTrimming(TextTrimming::CharacterEllipsis);
        stack.Children().Append(title);
        xc::TextBlock body;
        body.Text(toast->body);
        StyleText(body, L"captionSubtle");
        body.TextWrapping(TextWrapping::WrapWholeWords);
        body.TextTrimming(TextTrimming::CharacterEllipsis);
        body.MaxLines(tile.size == 3 ? 8 : tile.size == 2 ? 3 : 2);
        stack.Children().Append(body);
        face.Children().Append(stack);
        faces.push_back(iconFace);
        faces.push_back(face);
    }
    return faces;
}


// BADGE MAKER
// Makes the badge for a tile from a badge value: a count (capped at 99+) or a
// glyph name, or nullptr when there is nothing to show.
FrameworkElement MakeBadge(std::wstring const& value, int size) {
    if (value.empty() || value == L"0" || value == L"none") {
        return nullptr;
    }
    static const std::map<std::wstring, wchar_t const*> kGlyphs = {
        {L"newMessage", L""}, {L"alert", L""},
        {L"attention", L""},  {L"activity", L""},
        {L"alarm", L""},      {L"available", L""},
        {L"away", L""},       {L"busy", L""},
        {L"error", L""},      {L"paused", L""},
        {L"playing", L""},    {L"unavailable", L""},
    };
    FrameworkElement badge{nullptr};
    if (iswdigit(value[0])) {
        int n = _wtoi(value.c_str());
        xc::TextBlock t;
        t.Text(n > 99 ? L"99+" : std::to_wstring(n));
        t.FontSize(size == 0 ? 10 : 12);
        t.FontWeight(winrt::Windows::UI::Text::FontWeights::SemiBold());
        badge = t;
    } else {
        auto it = kGlyphs.find(value);
        badge = Glyph(it == kGlyphs.end() ? L"" : it->second, size == 0 ? 10 : 12);
    }
    badge.IsHitTestVisible(false);
    if (size == 0) {
        badge.HorizontalAlignment(HorizontalAlignment::Right);
        badge.VerticalAlignment(VerticalAlignment::Top);
        badge.Margin(ThicknessHelper::FromLengths(0, 2, 4, 0));
        return badge;
    }
    // Centered in a strip placed like a branding row, to line up with the name.
    badge.VerticalAlignment(VerticalAlignment::Center);
    xc::Grid slot;
    slot.Height(kBrandRow);
    slot.HorizontalAlignment(HorizontalAlignment::Right);
    slot.VerticalAlignment(VerticalAlignment::Bottom);
    slot.Margin(ThicknessHelper::FromLengths(0, 0, 8, kBrandBottom));
    slot.IsHitTestVisible(false);
    slot.Children().Append(badge);
    return slot;
}


// BADGE SETTER
// Sets a live app tile's badge from g_live, replacing the old one in place,
// and keeps the tile's branding rows clear of it.
void SetBadge(std::shared_ptr<TileChrome> const& chrome) {
    auto root = chrome->root.get();
    if (!root || !chrome->live || chrome->id.starts_with(L"rss:")) {
        return;
    }
    auto live = FindLive(chrome->id);
    std::wstring value = live ? live->badge : L"";
    if (value == chrome->badgeValue) {
        return;
    }
    uint32_t index = 0;
    if (chrome->badge && root.Children().IndexOf(chrome->badge, index)) {
        root.Children().RemoveAt(index);
    }
    chrome->badgeValue = value;
    chrome->badge = MakeBadge(value, chrome->size);
    if (!chrome->badge) {
        ReserveBadgeRoom(*chrome, 0);
        return;
    }
    // The width is known only after layout, and a count widens with its digits.
    std::weak_ptr<TileChrome> weak = chrome;
    chrome->badge.SizeChanged([weak](auto&&, SizeChangedEventArgs const& e) {
        if (auto c = weak.lock()) {
            ReserveBadgeRoom(*c, e.NewSize().Width);
        }
    });
    root.Children().Append(chrome->badge);
}


// BADGE UPDATER
// Updates every tile's badge from g_live in place, for a snapshot in which
// only badges changed.
void UpdateBadges() {
    for (auto const& chrome : g_chromes) {
        SetBadge(chrome);
    }
}


// FACE FLIPPER
// Flips a live tile to its next face: the old face slides up and out while
// the new one slides up into place.
void Flip(std::shared_ptr<FlipState> const& flip) {
    if (flip->faces.size() < 2) {
        return;
    }
    // Stop the last slide and set visibility here, so a slide that finishes
    // late (such as one started while Start was hidden) cannot hide the
    // current face.
    if (flip->sb) {
        flip->sb.Stop();
    }
    int prev = flip->current;
    flip->current = (prev + 1) % (int)flip->faces.size();
    for (int i = 0; i < (int)flip->faces.size(); i++) {
        bool shown = i == prev || i == flip->current;
        flip->faces[i].Visibility(shown ? Visibility::Visible : Visibility::Collapsed);
    }
    auto old = flip->faces[prev];
    auto now = flip->faces[flip->current];

    xa::Storyboard sb;
    auto slide = [&](FrameworkElement const& el, double from, double to) {
        xa::DoubleAnimation a;
        a.From(from);
        a.To(to);
        a.Duration(DurationHelper::FromTimeSpan(std::chrono::milliseconds(700)));
        xa::ExponentialEase ease;
        ease.Exponent(6);
        ease.EasingMode(xa::EasingMode::EaseOut);
        a.EasingFunction(ease);
        xa::Storyboard::SetTarget(a, el.RenderTransform());
        xa::Storyboard::SetTargetProperty(a, L"Y");
        sb.Children().Append(a);
    };
    slide(old, 0, -flip->height);
    slide(now, flip->height, 0);
    std::weak_ptr<FlipState> weak = flip;
    sb.Completed([weak, prev](auto&&, auto&&) {
        auto f = weak.lock();
        if (!f) {
            return;
        }
        if (f->current == prev) {
            Log(L"[live] stale flip completion ignored");
            return;
        }
        f->faces[prev].Visibility(Visibility::Collapsed);
    });
    flip->sb = sb;
    flip->flippedAt = GetTickCount64();
    sb.Begin();
}


// FLIP TICKER
// Ticks once a second and flips every live tile whose turn has come, each on
// its own 6 to 10 second rhythm so they never flip in unison.
void OnFlipTick() {
    ULONGLONG now = GetTickCount64();
    // A drag XAML never reports finished must not block redraws for good.
    if (g_dragActive && now - g_dragStartTick > 15000) {
        FinishDrag(L"timed out");
    }
    for (auto const& flip : g_flips) {
        if (now < flip->next || !flip->host.get()) {
            continue;
        }
        Flip(flip);
        flip->next = now + 6000 + rand() % 4000;
    }
}


// FLIP SETTLER
// Settles every live tile on its current face at rest when Start opens, so a
// flip begun while Start was hidden neither plays nor finishes on screen.
void SettleFlips() {
    int frozen = 0;
    ULONGLONG now = GetTickCount64(), oldest = 0;
    for (auto const& flip : g_flips) {
        if (flip->sb) {
            // A 700ms slide still Active well past its length means its clock
            // stalled while Start was hidden; a recent one proves nothing.
            ULONGLONG age = now - flip->flippedAt;
            if (age > 700 && flip->sb.GetCurrentState() == xa::ClockState::Active) {
                frozen++;
                oldest = (std::max)(oldest, age);
            }
            // Stopping also returns each face's slide offset to 0.
            flip->sb.Stop();
            flip->sb = nullptr;
        }
        for (int i = 0; i < (int)flip->faces.size(); i++) {
            flip->faces[i].Visibility(i == flip->current ? Visibility::Visible
                                                         : Visibility::Collapsed);
        }
        flip->next = now + 2000 + rand() % 6000;
    }
    Log(L"[live] open: %zu live tiles, %d slides frozen, oldest %llums",
        g_flips.size(), frozen, oldest);
}


// LIVE FACE ATTACHER
// Attaches a tile's live faces inside a clipped host, adds its badge, and
// registers it with the flip timer; returns the flip state, or nullptr when
// the tile is static.
std::shared_ptr<FlipState> AttachLiveFaces(xc::Grid const& tileRoot, Tile const& tile,
                                           std::shared_ptr<TileChrome> const& chrome,
                                           FrameworkElement const& iconFace) {
    double w = kSpanCols[tile.size] * kCell - 4;
    double h = kSpanRows[tile.size] * kCell - 4;
    std::shared_ptr<FlipState> flip;
    std::vector<std::wstring> links;
    auto faces = tile.live ? BuildLiveFaces(tile, *chrome, iconFace, links)
                           : std::vector<FrameworkElement>{};

    xc::Grid host;
    xm::RectangleGeometry clip;
    clip.Rect({0, 0, (float)w, (float)h});
    host.Clip(clip);
    if (faces.empty()) {
        host.Children().Append(iconFace);
    } else {
        for (size_t i = 0; i < faces.size(); i++) {
            faces[i].RenderTransform(xm::TranslateTransform());
            faces[i].Visibility(i == 0 ? Visibility::Visible : Visibility::Collapsed);
            host.Children().Append(faces[i]);
        }
        flip = std::make_shared<FlipState>();
        flip->host = winrt::make_weak(host);
        flip->faces = std::move(faces);
        flip->links = std::move(links);
        flip->height = h;
        flip->next = GetTickCount64() + 2000 + rand() % 6000;
        g_flips.push_back(flip);
    }
    // AllowDrop is not inherited, and a drop needs a source that allows it, so
    // the faces let drags through to the tile.
    host.IsHitTestVisible(false);
    tileRoot.Children().Append(host);
    SetBadge(chrome);
    return flip;
}


// =============================================================================
// TILES
// =============================================================================
// Group columns of groups, each a canvas of cells, with drag and drop
// between them.


// DRAG ACCEPTOR
// Accepts any of this mod's drags over a drop target, as the operation its
// source allows: Copy for an app row, Move for a tile or a group.
void AcceptDrag(xc::Panel const& target) {
    target.AllowDrop(true);
    target.DragOver([](auto&&, DragEventArgs const& e) {
        if (g_drag.kind != DragState::None) {
            e.AcceptedOperation(g_drag.kind == DragState::App
                                    ? dt::DataPackageOperation::Copy
                                    : dt::DataPackageOperation::Move);
        }
    });
}


// DRAGGED TILE MAKER
// Makes a copy of the tile the current drag would drop: the dragged tile, or
// a Medium tile for an app row.
Tile DraggedTile() {
    if (g_drag.kind == DragState::TileItem) {
        return g_layout.groups[g_drag.group].tiles[g_drag.tile];
    }
    return {g_drag.appId, 1, true};
}


// DROP CELL FINDER
// Finds the cell the dragged tile's top-left snaps to with the pointer at
// `pos` on a group's canvas, returned as {row, col}.
std::pair<int, int> DropCell(wf::Point pos) {
    int size = DraggedTile().size;
    int step = CellStep(size);
    double block = kCell * step;
    int col = (int)std::lround((pos.X - g_drag.grabX) / block) * step;
    int row = (int)std::lround((pos.Y - g_drag.grabY) / block) * step;
    col = std::clamp(col, 0, kGroupCells - kSpanCols[size]);
    return {std::max(row, 0), col - col % step};
}


// DROP ARRANGER
// Arranges group `gi`'s tiles as they would be with the current drag dropped
// at (row, col), or at the first free cell for row -1.
std::vector<Tile> ArrangeDrop(int gi, int row, int col) {
    auto tiles = g_layout.groups[gi].tiles;
    int anchor;
    if (g_drag.kind == DragState::TileItem && g_drag.group == gi) {
        anchor = g_drag.tile;
    } else {
        tiles.push_back(DraggedTile());
        anchor = (int)tiles.size() - 1;
    }
    tiles[anchor].row = row;
    tiles[anchor].col = col;
    ArrangeTiles(tiles, anchor);
    return tiles;
}


// TILE SLIDER
// Slides tile `i` of a group view by (dx, dy) from the cell it was laid out
// in, doing nothing when that is already where it is headed.
void SlideTile(GroupView& view, size_t i, double dx, double dy) {
    if (view.offsets[i] == std::pair{dx, dy}) {
        return;
    }
    auto el = view.tiles[i].get();
    if (!el) {
        return;
    }
    // A XAML transform rather than a composition one, so the tile's hit area
    // moves with it and AddTilt's TransformMatrix is left alone.
    auto move = el.RenderTransform().try_as<xm::TranslateTransform>();
    if (!move) {
        return;
    }
    view.offsets[i] = {dx, dy};
    auto& sb = view.slides[i];
    if (sb) {
        // Stop snaps to the base value, so the base is first moved to where
        // the running slide has the tile, which the next slide starts from.
        double x = move.X();
        double y = move.Y();
        sb.Stop();
        move.X(x);
        move.Y(y);
    } else {
        sb = xa::Storyboard();
        for (auto prop : {L"X", L"Y"}) {
            xa::DoubleAnimation a;
            a.Duration(DurationHelper::FromTimeSpan(std::chrono::milliseconds(200)));
            xa::ExponentialEase ease;
            ease.Exponent(4);
            ease.EasingMode(xa::EasingMode::EaseOut);
            a.EasingFunction(ease);
            xa::Storyboard::SetTarget(a, move);
            xa::Storyboard::SetTargetProperty(a, prop);
            sb.Children().Append(a);
        }
    }
    sb.Children().GetAt(0).as<xa::DoubleAnimation>().To(dx);
    sb.Children().GetAt(1).as<xa::DoubleAnimation>().To(dy);
    sb.Begin();
}


// DROP PREVIEWER
// Previews dropping the current drag at (row, col) in group `gi` by sliding
// the group's tiles to where they would land, since rebuilding them mid-drag
// would end the drag.
void PreviewDrop(int gi, int row, int col) {
    if (gi == g_previewGroup && row == g_previewRow && col == g_previewCol) {
        return;
    }
    if (gi != g_previewGroup) {
        ClearDropPreview(true);
    }
    if (gi >= (int)g_groupViews.size()) {
        return;
    }
    auto& view = g_groupViews[gi];
    auto canvas = view.canvas.get();
    auto tiles = ArrangeDrop(gi, row, col);
    if (!canvas || view.cells.size() > tiles.size()) {
        return;
    }
    for (size_t i = 0; i < view.cells.size(); i++) {
        SlideTile(view, i, (tiles[i].col - view.cells[i].second) * kCell,
                  (tiles[i].row - view.cells[i].first) * kCell);
    }
    // Growing the canvas over pushed tiles keeps the pointer on the drop
    // target when it follows them down.
    canvas.Height(CanvasRows(std::max(view.rows, GroupRows(tiles))) * kCell);
    g_previewGroup = gi;
    g_previewRow = row;
    g_previewCol = col;
}


// DROP PREVIEW CLEARER
// Clears the drop preview, sliding its tiles back home when `animate`, else
// only forgetting it because a redraw is about to replace them.
void ClearDropPreview(bool animate) {
    int gi = g_previewGroup;
    g_previewGroup = -1;
    if (!animate || gi < 0 || gi >= (int)g_groupViews.size()) {
        return;
    }
    auto& view = g_groupViews[gi];
    for (size_t i = 0; i < view.tiles.size(); i++) {
        SlideTile(view, i, 0, 0);
    }
    if (auto canvas = view.canvas.get()) {
        canvas.Height(CanvasRows(view.rows) * kCell);
    }
}


// DRAGGED TILE REMOVER
// Removes a dragged tile from the group it was dragged out of.
void RemoveDraggedTile() {
    if (g_drag.kind == DragState::TileItem) {
        auto& tiles = g_layout.groups[g_drag.group].tiles;
        tiles.erase(tiles.begin() + g_drag.tile);
    }
}


// TILE DROPPER
// Drops the current drag in group `gi`: a tile or app lands at (row, col),
// pushing tiles it covers down, or at the first free cell when row is -1;
// a group is moved in front of `gi`.
void DropAt(int gi, int row, int col) {
    auto& groups = g_layout.groups;
    Log(L"[drag] drop kind %d at group %d cell %d,%d", (int)g_drag.kind, gi,
        row, col);
    if (g_drag.kind == DragState::None) {
        return;
    }
    ClearDropPreview(false);
    if (g_drag.kind == DragState::GroupItem) {
        int from = g_drag.group;
        if (from != gi) {
            Group moved = groups[from];
            moved.column = groups[gi].column;
            groups.erase(groups.begin() + from);
            groups.insert(groups.begin() + (from < gi ? gi - 1 : gi),
                          std::move(moved));
        }
    } else {
        // The same arrangement PreviewDrop showed, so the drop lands there.
        auto tiles = ArrangeDrop(gi, row, col);
        if (g_drag.group != gi) {
            RemoveDraggedTile();
        }
        groups[gi].tiles = std::move(tiles);
    }
    g_drag.kind = DragState::None;
    Commit();
}


// NEW GROUP DROPPER
// Drops the current drag into a new group at the end of `column`, or moves a
// dragged group there.
void DropInNewGroup(int column) {
    auto& groups = g_layout.groups;
    if (g_drag.kind == DragState::None) {
        return;
    }
    ClearDropPreview(false);
    if (g_drag.kind == DragState::GroupItem) {
        Group moved = groups[g_drag.group];
        moved.column = column;
        groups.erase(groups.begin() + g_drag.group);
        groups.push_back(std::move(moved));
    } else {
        Tile t = DraggedTile();
        t.row = t.col = -1;
        RemoveDraggedTile();
        groups.push_back({L"", column, {t}});
    }
    g_drag.kind = DragState::None;
    Commit();
}


// TILE BUILDER
// Builds one tile at its cell on the group canvas: accent fill, icon, label,
// tap to launch, drag to move, and a right-click menu to resize or unpin.
xc::Grid BuildTile(int gi, int ti) {
    Tile const& tile = g_layout.groups[gi].tiles[ti];
    auto accent = wui::ViewManagement::UISettings().GetColorValue(
        wui::ViewManagement::UIColorType::AccentDark1);

    xc::Grid t;
    t.Margin(ThicknessHelper::FromUniformLength(2));
    t.Width(kSpanCols[tile.size] * kCell - 4);
    t.Height(kSpanRows[tile.size] * kCell - 4);
    xc::Canvas::SetLeft(t, tile.col * kCell);
    xc::Canvas::SetTop(t, tile.row * kCell);
    // Moved by PreviewDrop during a drag.
    t.RenderTransform(xm::TranslateTransform());
    // Tiles keep white text on the accent fill in both themes, as in Windows 10.
    t.RequestedTheme(ElementTheme::Dark);
    accent.A = 0xE6;
    xm::SolidColorBrush fill(accent);
    AddHover(t, fill);
    AddTilt(t);

    bool isFeed = tile.id.starts_with(L"rss:");
    std::wstring name = g_names.count(tile.id) ? g_names[tile.id] : tile.id;
    if (isFeed) {
        auto it = g_live.feeds.find(tile.id.substr(4));
        name = it != g_live.feeds.end() && !it->second.title.empty()
                   ? it->second.title
                   : tile.id.substr(4);
    }

    auto chrome = std::make_shared<TileChrome>();
    chrome->id = tile.id;
    chrome->name = name;
    chrome->size = tile.size;
    chrome->live = tile.live;
    chrome->root = winrt::make_weak(t);
    g_chromes.push_back(chrome);

    // The plain icon face, which is also a live tile's first face.
    xc::Grid iconFace;
    double iconSize = tile.size == 0 ? 24 : tile.size == 3 ? 72 : 40;
    if (isFeed) {
        auto g = Glyph(L"\uE774", iconSize * 0.8);
        g.HorizontalAlignment(HorizontalAlignment::Center);
        g.VerticalAlignment(VerticalAlignment::Center);
        iconFace.Children().Append(g);
    } else {
        auto img = AppImage(tile.id, iconSize);
        img.HorizontalAlignment(HorizontalAlignment::Center);
        img.VerticalAlignment(VerticalAlignment::Center);
        iconFace.Children().Append(img);
    }
    AddBranding(iconFace, *chrome, true, false);
    auto flip = AttachLiveFaces(t, tile, chrome, iconFace);
    xc::ToolTipService::SetToolTip(t, winrt::box_value(name));

    std::wstring id = tile.id;
    t.Tapped([id, isFeed, flip](auto&&, auto&&) {
        if (!isFeed) {
            Launch(id);
            return;
        }
        // A feed tile opens the headline on screen, else the feed itself.
        std::wstring link = id.substr(4);
        if (flip && flip->current < (int)flip->links.size() &&
            !flip->links[flip->current].empty()) {
            link = flip->links[flip->current];
        }
        ShellExecuteW(nullptr, L"open", link.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    });

    xc::MenuFlyout menu;
    xc::MenuFlyoutSubItem resize;
    resize.Text(L"Resize");
    for (int s = 0; s < 4; s++) {
        xc::ToggleMenuFlyoutItem item;
        item.Text(kSizeNames[s]);
        item.IsChecked(s == tile.size);
        item.Click([gi, ti, s](auto&&, auto&&) {
            auto& tiles = g_layout.groups[gi].tiles;
            tiles[ti].size = s;
            // Anchored, so the resized tile keeps its cell and pushes others.
            ArrangeTiles(tiles, ti);
            Commit();
        });
        resize.Items().Append(item);
    }
    menu.Items().Append(resize);
    menu.Items().Append(MenuItem(
        tile.live ? L"Turn live tile off" : L"Turn live tile on", [gi, ti] {
            auto& t = g_layout.groups[gi].tiles[ti];
            t.live = !t.live;
            Commit();
        }));
    menu.Items().Append(MenuItem(L"Unpin from Start", [gi, ti] {
        auto& tiles = g_layout.groups[gi].tiles;
        tiles.erase(tiles.begin() + ti);
        Commit();
    }));
    t.ContextFlyout(menu);

    EnableDrag(t);
    t.DragStarting([gi, ti, id](UIElement const& sender,
                                DragStartingEventArgs const& e) {
        g_drag = {DragState::TileItem, id, gi, ti};
        // Plus the margin, since grab offsets count from the tile's cell.
        auto grab = e.GetPosition(sender);
        g_drag.grabX = grab.X + 2;
        g_drag.grabY = grab.Y + 2;
        SizeGroupCanvases();
        e.Data().SetText(id);
        e.Data().RequestedOperation(dt::DataPackageOperation::Move);
    });
    // No Drop handler: a drop bubbles to the group canvas, which works out
    // the cell from the pointer wherever on the group it lands.
    AcceptDrag(t);
    return t;
}


// GROUP BUILDER
// Builds a group: a drag grip, an editable name, and its canvas of tiles,
// each at its own cell; registers the canvas in g_groupViews.
UIElement BuildGroup(int gi) {
    Group const& group = g_layout.groups[gi];
    xc::StackPanel panel;
    panel.Width(kGroupWidth);
    panel.Margin(ThicknessHelper::FromLengths(0, 0, 0, 24));

    xc::Grid header;
    header.ColumnDefinitions().Append(xc::ColumnDefinition());
    auto gripCol = xc::ColumnDefinition();
    gripCol.Width(GridLengthHelper::FromPixels(32));
    header.ColumnDefinitions().Append(gripCol);

    xc::TextBox name;
    name.Text(group.name);
    name.PlaceholderText(L"Name group");
    name.Background(Brush(0, 0, 0, 0));
    name.BorderThickness(ThicknessHelper::FromUniformLength(0));
    name.FontSize(14);
    name.LostFocus([gi](wf::IInspectable const& s, auto&&) {
        if (gi < (int)g_layout.groups.size()) {
            g_layout.groups[gi].name = s.as<xc::TextBox>().Text();
            SaveLayout();
        }
    });
    header.Children().Append(name);

    xc::Grid grip;
    grip.Children().Append(Glyph(L"", 14));
    xc::ToolTipService::SetToolTip(grip, winrt::box_value(L"Drag to move group"));
    xc::Grid::SetColumn(grip, 1);
    AddHover(grip, Brush(0, 0, 0, 0));
    // Opacity, not Visibility, so the header never reflows and the handle
    // stays hit-testable the moment the pointer arrives.
    grip.Opacity(0);
    header.Background(Brush(0, 0, 0, 0));
    auto weakGrip = winrt::make_weak(grip);
    header.PointerEntered([weakGrip](auto&&, auto&&) {
        if (auto g = weakGrip.get()) g.Opacity(1);
    });
    header.PointerExited([weakGrip](wf::IInspectable const& s,
                                    xi::PointerRoutedEventArgs const& e) {
        // The header's own exit is trusted even inside its rect, which a
        // clipped or popup-covered header leaves without moving outside it.
        auto src = e.OriginalSource();
        bool own = src && src.as<wf::IUnknown>() == s.as<wf::IUnknown>();
        // Exits bubbled up from the name box and the handle hide it only
        // when the pointer is actually outside the header.
        auto h = s.as<FrameworkElement>();
        auto p = e.GetCurrentPoint(h).Position();
        if (!own && p.X >= 0 && p.Y >= 0 && p.X < h.ActualWidth() &&
            p.Y < h.ActualHeight()) {
            return;
        }
        if (auto g = weakGrip.get()) g.Opacity(0);
    });
    EnableDrag(grip);
    grip.DragStarting([gi](UIElement const&, DragStartingEventArgs const& e) {
        g_drag = {DragState::GroupItem, L"", gi, -1};
        e.Data().SetText(L"group");
        e.Data().RequestedOperation(dt::DataPackageOperation::Move);
    });
    header.Children().Append(grip);
    AcceptDrag(header);
    header.DragOver([](auto&&, auto&&) { ClearDropPreview(true); });
    header.Drop([gi](auto&&, DragEventArgs const& e) {
        e.Handled(true);
        DropAt(gi, -1, -1);
    });
    panel.Children().Append(header);

    GroupView view;
    view.rows = GroupRows(group.tiles);
    xc::Canvas canvas;
    canvas.Width(kGroupWidth);
    canvas.Height(CanvasRows(view.rows) * kCell);
    canvas.Background(Brush(0, 0, 0, 0));
    AcceptDrag(canvas);
    canvas.DragOver([gi](wf::IInspectable const& s, DragEventArgs const& e) {
        if (g_drag.kind == DragState::App || g_drag.kind == DragState::TileItem) {
            auto [row, col] = DropCell(e.GetPosition(s.as<UIElement>()));
            PreviewDrop(gi, row, col);
        }
    });
    canvas.DragLeave([gi](wf::IInspectable const& s, DragEventArgs const& e) {
        // Moving onto one of its own tiles raises this too, so only a pointer
        // outside the canvas ends the preview.
        auto fe = s.as<FrameworkElement>();
        auto p = e.GetPosition(fe);
        if (g_previewGroup == gi &&
            (p.X < 0 || p.Y < 0 || p.X >= fe.ActualWidth() ||
             p.Y >= fe.ActualHeight())) {
            ClearDropPreview(true);
        }
    });
    canvas.Drop([gi](wf::IInspectable const& s, DragEventArgs const& e) {
        e.Handled(true);
        if (g_drag.kind == DragState::GroupItem) {
            DropAt(gi, -1, -1);
            return;
        }
        auto [row, col] = DropCell(e.GetPosition(s.as<UIElement>()));
        DropAt(gi, row, col);
    });
    view.canvas = winrt::make_weak(canvas);
    for (int ti = 0; ti < (int)group.tiles.size(); ti++) {
        auto t = BuildTile(gi, ti);
        canvas.Children().Append(t);
        view.tiles.push_back(winrt::make_weak(t.as<FrameworkElement>()));
        view.cells.push_back({group.tiles[ti].row, group.tiles[ti].col});
        view.offsets.push_back({0, 0});
        view.slides.push_back(nullptr);
    }
    g_groupViews.push_back(std::move(view));
    panel.Children().Append(canvas);
    return panel;
}


// NEW GROUP ZONE BUILDER
// Builds the faint drop zone at the bottom of a column that starts a group,
// visible only during a drag (ToggleNewGroupZones).
UIElement BuildNewGroupZone(int column) {
    xc::Grid zone;
    zone.Width(kGroupWidth);
    zone.Height(56);
    zone.Visibility(g_dragActive ? Visibility::Visible : Visibility::Collapsed);
    g_newGroupZones.push_back(winrt::make_weak(zone));
    zone.Background(Brush(0, 0, 0, 0));
    xc::TextBlock t;
    t.Text(L"Drop here to start a new group");
    t.Opacity(0.35);
    t.FontSize(12);
    t.VerticalAlignment(VerticalAlignment::Center);
    t.HorizontalAlignment(HorizontalAlignment::Center);
    zone.Children().Append(t);
    AcceptDrag(zone);
    zone.DragOver([](auto&&, auto&&) { ClearDropPreview(true); });
    zone.Drop([column](auto&&, DragEventArgs const& e) {
        e.Handled(true);
        DropInNewGroup(column);
    });
    return zone;
}


// THE TILE RENDERER
// Renders every group into its column, then sizes Start to fit the columns.
void RenderTiles() {
    if (!g_tileColumns) {
        return;
    }
    g_tileColumns.Children().Clear();
    g_flips.clear();
    g_chromes.clear();
    g_newGroupZones.clear();
    g_groupViews.clear();
    g_previewGroup = -1;
    {
        std::vector<std::wstring> urls;
        for (auto const& g : g_layout.groups) {
            for (auto const& t : g.tiles) {
                if (t.id.starts_with(L"rss:")) urls.push_back(t.id.substr(4));
            }
        }
        std::lock_guard lock(g_liveMutex);
        g_feedUrls = std::move(urls);
    }
    int cols = g_layout.columns;
    std::vector<xc::StackPanel> columns;
    for (int c = 0; c < cols; c++) {
        xc::StackPanel col;
        col.Width(kGroupWidth);
        col.Margin(ThicknessHelper::FromLengths(0, 0, 32, 0));
        g_tileColumns.Children().Append(col);
        columns.push_back(col);
    }
    for (int gi = 0; gi < (int)g_layout.groups.size(); gi++) {
        int c = std::clamp(g_layout.groups[gi].column, 0, cols - 1);
        columns[c].Children().Append(BuildGroup(gi));
    }
    for (int c = 0; c < cols; c++) {
        columns[c].Children().Append(BuildNewGroupZone(c));
    }
    if (g_root) {
        g_root.Width(kRailWidth + kListWidth + 24 +
                     cols * (kGroupWidth + 32));
    }
}


// FEED BAR BUILDER
// Builds the hidden bar above the tiles where a feed URL is entered; inline
// rather than a Flyout, since popups get clipped at Start's frame edge.
xc::Grid BuildFeedBar() {
    xc::Grid bar;
    bar.Visibility(Visibility::Collapsed);
    bar.Margin(ThicknessHelper::FromLengths(24, 12, 24, 0));
    for (auto w : {GridLengthHelper::FromValueAndType(1, GridUnitType::Star),
                   GridLengthHelper::Auto(), GridLengthHelper::Auto()}) {
        xc::ColumnDefinition cd;
        cd.Width(w);
        bar.ColumnDefinitions().Append(cd);
    }
    xc::TextBox url;
    url.PlaceholderText(L"RSS or Atom feed URL");
    bar.Children().Append(url);

    auto weakBar = winrt::make_weak(bar);
    auto close = [weakBar] {
        if (auto b = weakBar.get()) b.Visibility(Visibility::Collapsed);
    };
    auto add = [url, close] {
        std::wstring u(url.Text());
        url.Text(L"");
        close();
        if (u.empty()) return;
        if (u.find(L"://") == std::wstring::npos) u = L"https://" + u;
        if (g_layout.groups.empty()) g_layout.groups.push_back({L"", 0, {}});
        AppendTile(g_layout.groups[0].tiles, {L"rss:" + u, 2, true});
        Commit();
    };
    url.KeyDown([add, close](auto&&, xi::KeyRoutedEventArgs const& e) {
        using winrt::Windows::System::VirtualKey;
        if (e.Key() == VirtualKey::Enter) add();
        if (e.Key() == VirtualKey::Escape) close();
    });

    xc::Button addButton;
    addButton.Content(winrt::box_value(L"Add tile"));
    addButton.Margin(ThicknessHelper::FromLengths(8, 0, 0, 0));
    addButton.Click([add](auto&&, auto&&) { add(); });
    xc::Grid::SetColumn(addButton, 1);
    bar.Children().Append(addButton);

    xc::Button cancel;
    cancel.Content(winrt::box_value(L"Cancel"));
    cancel.Margin(ThicknessHelper::FromLengths(8, 0, 0, 0));
    cancel.Click([close](auto&&, auto&&) { close(); });
    xc::Grid::SetColumn(cancel, 2);
    bar.Children().Append(cancel);
    return bar;
}


// TILE AREA BUILDER
// Builds the feed bar over the scrolling tile area, whose right-click menu
// sets the number of group columns and adds feed tiles.
UIElement BuildTileArea() {
    xc::Grid area;
    xc::RowDefinition barRow;
    barRow.Height(GridLengthHelper::Auto());
    area.RowDefinitions().Append(barRow);
    area.RowDefinitions().Append(xc::RowDefinition());
    auto bar = BuildFeedBar();
    area.Children().Append(bar);

    xc::ScrollViewer scroll;
    g_tileColumns = xc::StackPanel();
    g_tileColumns.Orientation(xc::Orientation::Horizontal);
    // A margin on the content rather than ScrollViewer.Padding, which insets
    // the clip and left a band where scrolled tiles vanished short of the frame.
    g_tileColumns.Margin(ThicknessHelper::FromLengths(24, 16, 0, 16));
    scroll.Content(g_tileColumns);
    xc::Grid::SetRow(scroll, 1);
    area.Children().Append(scroll);

    xc::MenuFlyout menu;
    for (int n = 1; n <= 4; n++) {
        menu.Items().Append(MenuItem(
            (std::to_wstring(n) + (n == 1 ? L" column" : L" columns")).c_str(),
            [n] {
                g_layout.columns = n;
                Commit();
            }));
    }
    menu.Items().Append(xc::MenuFlyoutSeparator());
    auto weakBar = winrt::make_weak(bar);
    menu.Items().Append(MenuItem(L"Add RSS feed tile...", [weakBar] {
        auto b = weakBar.get();
        if (!b) return;
        b.Visibility(Visibility::Visible);
        b.Children().GetAt(0).as<xc::TextBox>().Focus(FocusState::Programmatic);
    }));
    scroll.ContextFlyout(menu);
    RenderTiles();
    return area;
}



// =============================================================================
// THEME AND MOTION
// =============================================================================
// Follows the Windows light or dark mode and accent colour, and plays the tile
// entrance when Start opens.


// DARK MODE DETECTOR
// Detects whether Windows apps use dark mode, from the app background colour.
bool IsDarkMode() {
    auto bg = wui::ViewManagement::UISettings().GetColorValue(
        wui::ViewManagement::UIColorType::Background);
    return bg.R < 128;
}


// BACKDROP BUILDER
// Builds the blurred background as a composition host-backdrop visual under a
// tint layer, both spanning g_root's columns; leaves g_tintLayer null on
// failure so ApplyTheme falls back to XAML acrylic.
// XAML's AcrylicBrush turns solid whenever Start loses focus, which darkened
// Start on every launch and drag; the composition brush has no such policy.
void BuildBackdrop() {
    g_tintLayer = nullptr;
    try {
        int span = (int)g_root.ColumnDefinitions().Size();
        xc::Grid blurHost;
        xc::Grid::SetColumnSpan(blurHost, span);
        auto compositor =
            Hosting::ElementCompositionPreview::GetElementVisual(blurHost).Compositor();
        auto sprite = compositor.CreateSpriteVisual();
        sprite.Brush(compositor.CreateHostBackdropBrush());
        Hosting::ElementCompositionPreview::SetElementChildVisual(blurHost, sprite);
        blurHost.SizeChanged([sprite](auto&&, SizeChangedEventArgs const& e) {
            auto size = e.NewSize();
            sprite.Size({size.Width, size.Height});
        });

        xc::Grid tint;
        xc::Grid::SetColumnSpan(tint, span);
        g_root.Children().Append(blurHost);
        g_root.Children().Append(tint);
        g_tintLayer = tint;
    } catch (winrt::hresult_error const& e) {
        Log(L"[backdrop] composition blur failed, using acrylic: %08X",
            e.code().value);
    }
}


// THEME APPLIER
// Applies the current mode to the root: XAML theme and acrylic tint.
void ApplyTheme() {
    g_dark = IsDarkMode();
    if (!g_root) {
        return;
    }
    auto tint = g_dark ? wui::ColorHelper::FromArgb(0xFF, 0x1F, 0x1F, 0x1F)
                       : wui::ColorHelper::FromArgb(0xFF, 0xE6, 0xE6, 0xE6);
    g_root.RequestedTheme(g_dark ? ElementTheme::Dark : ElementTheme::Light);
    if (g_tintLayer) {
        tint.A = g_dark ? 0xBF : 0x99;
        g_tintLayer.Background(xm::SolidColorBrush(tint));
    } else {
        xm::AcrylicBrush acrylic;
        acrylic.BackgroundSource(xm::AcrylicBackgroundSource::HostBackdrop);
        acrylic.TintColor(tint);
        acrylic.TintOpacity(g_dark ? 0.75 : 0.6);
        acrylic.FallbackColor(tint);
        g_root.Background(acrylic);
    }
    if (g_jumpOverlay) {
        g_jumpOverlay.Background(g_dark ? Brush(0xF0, 0x1F, 0x1F, 0x1F)
                                        : Brush(0xF0, 0xE6, 0xE6, 0xE6));
    }
}


// THEME CHANGE HANDLER
// Re-themes and redraws when the mode or accent changes; UISettings raises
// this off the UI thread, so it hops onto Start's dispatcher.
void OnColorValuesChanged() {
    if (auto d = g_dispatcher) {
        d.RunAsync(wui::Core::CoreDispatcherPriority::Normal, [] {
            if (!g_unloading && g_injected) {
                ApplyTheme();
                RenderAppList();
                RenderTiles();
            }
        });
    }
}


// ENTRANCE PLAYER
// Plays Windows 10's tile entrance: each group column rises and fades in,
// staggered left to right.
void PlayEntrance() {
    if (!g_tileColumns) {
        return;
    }
    xa::Storyboard sb;
    auto children = g_tileColumns.Children();
    for (uint32_t i = 0; i < children.Size(); i++) {
        auto col = children.GetAt(i).as<FrameworkElement>();
        if (!col.RenderTransform().try_as<xm::TranslateTransform>()) {
            col.RenderTransform(xm::TranslateTransform());
        }
        auto begin = std::chrono::milliseconds(40 * i);
        auto dur = DurationHelper::FromTimeSpan(std::chrono::milliseconds(450));
        xa::ExponentialEase ease;
        ease.Exponent(6);
        ease.EasingMode(xa::EasingMode::EaseOut);

        xa::DoubleAnimation rise;
        rise.From(80.0);
        rise.To(0.0);
        rise.Duration(dur);
        rise.BeginTime(wf::TimeSpan(begin));
        rise.EasingFunction(ease);
        xa::Storyboard::SetTarget(rise, col.RenderTransform());
        xa::Storyboard::SetTargetProperty(rise, L"Y");
        sb.Children().Append(rise);

        xa::DoubleAnimation fade;
        fade.From(0.0);
        fade.To(1.0);
        fade.Duration(dur);
        fade.BeginTime(wf::TimeSpan(begin));
        xa::Storyboard::SetTarget(fade, col);
        xa::Storyboard::SetTargetProperty(fade, L"Opacity");
        sb.Children().Append(fade);
    }
    sb.Begin();
}



// =============================================================================
// INJECTION
// =============================================================================
// Swaps Start's content for this mod's UI on Start's UI thread, and back.


// FRAME ROOT FINDER
// Finds Grid#FrameRoot, the panel under Start's StartBlendedFlexFrame.
xc::Panel FindFrameRoot() {
    auto window = Window::Current();
    auto content = window ? window.Content() : nullptr;
    if (!content) {
        return nullptr;
    }
    std::vector<DependencyObject> queue{content};
    for (size_t i = 0; i < queue.size() && i < 64; i++) {
        auto fe = queue[i].try_as<FrameworkElement>();
        if (fe && fe.Name() == L"FrameRoot") {
            return fe.try_as<xc::Panel>();
        }
        int n = xm::VisualTreeHelper::GetChildrenCount(queue[i]);
        for (int c = 0; c < n; c++) {
            queue.push_back(xm::VisualTreeHelper::GetChild(queue[i], c));
        }
    }
    return nullptr;
}


// APPS APPLIER
// Applies apps the worker enumerated: builds icons, then redraws the list and
// tiles, seeding a layout if there is none yet.
void ApplyPendingApps() {
    std::shared_ptr<std::vector<AppEntry>> apps;
    {
        std::lock_guard lock(g_pendingMutex);
        apps.swap(g_pendingApps);
    }
    if (!apps) {
        return;
    }
    g_apps = std::move(*apps);
    g_names.clear();
    g_icons.clear();
    for (auto& app : g_apps) {
        g_names[app.id] = app.name;
        if (app.bgra.empty()) {
            continue;
        }
        xm::Imaging::WriteableBitmap bmp(app.w, app.h);
        memcpy(bmp.PixelBuffer().data(), app.bgra.data(), app.bgra.size());
        bmp.Invalidate();
        g_icons.emplace(app.id, bmp);
        app.bgra = {};
    }
    Log(L"[apps] %zu apps, %zu icons", g_apps.size(), g_icons.size());
    if (g_layout.groups.empty() && !LoadLayout()) {
        SeedLayout();
    }
    RenderAppList();
    RenderTiles();
}


// THE INJECTOR
// Injects the mod's UI into Start once FrameRoot exists, hiding Start's own
// children; safe to call repeatedly.
void Inject() {
    try {
        ApplyPendingApps();
        ApplyPendingLive();
        auto frame = FindFrameRoot();
        if (!frame) {
            return;
        }
        for (auto const& child : frame.Children()) {
            auto fe = child.try_as<FrameworkElement>();
            if (fe && fe.Name() == kRootName) {
                return;
            }
        }

        g_dispatcher = Window::Current().Dispatcher();
        g_hidden.clear();
        for (auto const& child : frame.Children()) {
            g_hidden.emplace_back(winrt::make_weak(child), child.Visibility());
            child.Visibility(Visibility::Collapsed);
        }
        LoadLayout();

        g_root = xc::Grid();
        g_root.Name(kRootName);
        g_root.Height(kStartHeight);
        g_root.HorizontalAlignment(HorizontalAlignment::Left);
        g_root.VerticalAlignment(VerticalAlignment::Bottom);

        for (double w : {kRailWidth, kListWidth}) {
            xc::ColumnDefinition cd;
            cd.Width(GridLengthHelper::FromPixels(w));
            g_root.ColumnDefinitions().Append(cd);
        }
        g_root.ColumnDefinitions().Append(xc::ColumnDefinition());

        BuildBackdrop();
        ApplyTheme();
        g_root.Children().Append(BuildRail());
        auto apps = BuildAppColumn();
        xc::Grid::SetColumn(apps.as<FrameworkElement>(), 1);
        g_root.Children().Append(apps);
        auto tiles = BuildTileArea();
        xc::Grid::SetColumn(tiles.as<FrameworkElement>(), 2);
        g_root.Children().Append(tiles);

        frame.Children().Append(g_root);
        g_frameRoot = winrt::make_weak(frame);
        g_injected = true;

        g_flipTimer = DispatcherTimer();
        g_flipTimer.Interval(std::chrono::seconds(1));
        g_flipTimer.Tick([](auto&&, auto&&) { OnFlipTick(); });
        g_flipTimer.Start();

        g_uiSettings = wui::ViewManagement::UISettings();
        g_colorToken = g_uiSettings.ColorValuesChanged(
            [](auto&&, auto&&) { OnColorValuesChanged(); });
        // Start is also re-activated by clicks inside it, so only an
        // activation after over a second out of focus counts as an opening.
        g_activatedToken = Window::Current().Activated(
            [](auto&&, wui::Core::WindowActivatedEventArgs const& e) {
                static ULONGLONG deactivatedAt = 0;
                auto state = e.WindowActivationState();
                ULONGLONG now = GetTickCount64();
                if (state == wui::Core::CoreWindowActivationState::Deactivated) {
                    deactivatedAt = now;
                    return;
                }
                bool opened = deactivatedAt && now - deactivatedAt > 1000;
                Log(L"[activate] state %d, %llums after deactivation%s",
                    (int)state, deactivatedAt ? now - deactivatedAt : 0,
                    opened ? L", playing entrance" : L"");
                deactivatedAt = 0;
                if (opened) {
                    SettleFlips();
                    PlayEntrance();
                }
            });

        auto bounds = Window::Current().Bounds();
        Log(L"[inject] done; window %.0fx%.0f, root width %.0f", bounds.Width,
            bounds.Height, g_root.Width());
    } catch (winrt::hresult_error const& e) {
        Log(L"[inject] failed: %08X %s", e.code().value, e.message().c_str());
    }
}


// THE REMOVER
// Removes the mod's UI and restores Start's own children.
void Remove() {
    try {
        if (auto frame = g_frameRoot.get()) {
            uint32_t index;
            if (g_root && frame.Children().IndexOf(g_root, index)) {
                frame.Children().RemoveAt(index);
            }
        }
        for (auto& [weak, vis] : g_hidden) {
            if (auto el = weak.get()) {
                el.Visibility(vis);
            }
        }
    } catch (...) {
    }
    if (g_flipTimer) {
        g_flipTimer.Stop();
        g_flipTimer = nullptr;
    }
    try {
        if (g_uiSettings) g_uiSettings.ColorValuesChanged(g_colorToken);
        if (g_activatedToken) Window::Current().Activated(g_activatedToken);
    } catch (...) {
    }
    g_uiSettings = nullptr;
    g_activatedToken = {};
    g_flips.clear();
    g_chromes.clear();
    g_groupViews.clear();
    g_previewGroup = -1;
    g_hidden.clear();
    g_letterHeaders.clear();
    g_icons.clear();
    g_root = nullptr;
    g_tintLayer = nullptr;
    g_appList = nullptr;
    g_appScroll = nullptr;
    g_jumpOverlay = nullptr;
    g_tileColumns = nullptr;
    g_dispatcher = nullptr;
    g_injected = false;
}



// =============================================================================
// START UI THREAD ACCESS
// =============================================================================
// Gets onto Start's XAML thread, the pattern used by Start Menu Groups.


// START WINDOW FINDER
// Finds this process's CoreWindow, which hosts Start's XAML.
HWND FindStartWindow() {
    struct Find {
        DWORD pid;
        HWND found;
    } f{GetCurrentProcessId(), nullptr};
    EnumWindows(
        [](HWND hwnd, LPARAM lp) -> BOOL {
            auto* f = (Find*)lp;
            DWORD pid = 0;
            WCHAR cls[64];
            GetWindowThreadProcessId(hwnd, &pid);
            if (pid == f->pid && GetClassNameW(hwnd, cls, ARRAYSIZE(cls)) &&
                wcscmp(cls, L"Windows.UI.Core.CoreWindow") == 0) {
                f->found = hwnd;
                return FALSE;
            }
            return TRUE;
        },
        (LPARAM)&f);
    return f.found;
}


// WINDOW THREAD RUNNER
// Runs `proc` on `hwnd`'s thread through a one-shot WH_CALLWNDPROC hook, and
// waits for it to finish.
void RunFromWindowThread(HWND hwnd, void (*proc)()) {
    static const UINT msg =
        RegisterWindowMessageW(L"Windhawk_RunFromWindowThread_" WH_MOD_ID);
    DWORD tid = GetWindowThreadProcessId(hwnd, nullptr);
    if (!tid) {
        return;
    }
    if (tid == GetCurrentThreadId()) {
        proc();
        return;
    }
    HHOOK hook = SetWindowsHookExW(
        WH_CALLWNDPROC,
        [](int code, WPARAM wp, LPARAM lp) -> LRESULT {
            auto* cwp = (const CWPSTRUCT*)lp;
            if (code == HC_ACTION && cwp->message == msg) {
                ((void (*)())cwp->lParam)();
            }
            return CallNextHookEx(nullptr, code, wp, lp);
        },
        nullptr, tid);
    if (!hook) {
        return;
    }
    SendMessageW(hwnd, msg, 0, (LPARAM)proc);
    UnhookWindowsHookEx(hook);
}



// =============================================================================
// WINDHAWK ENTRY POINTS
// =============================================================================
// A worker enumerates apps and keeps the UI injected while the mod is loaded.


// THE MOD INITIALIZER
// Initializes the mod: starts the worker that enumerates apps, then polls
// live data every 10s and re-injects every 2s in case Start rebuilt its frame.
BOOL Wh_ModInit() {
    Log(L"init %s", WH_MOD_VERSION);
    g_worker = std::thread([] {
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        auto apps = std::make_shared<std::vector<AppEntry>>(EnumerateApps());
        {
            std::lock_guard lock(g_pendingMutex);
            g_pendingApps = apps;
        }
        LiveSnapshot lastLive;
        std::string lastSignature;
        for (int tick = 0; !g_unloading; tick++) {
            // Live data every 10s; injection checks every 2s.
            if (tick % 5 == 0) {
                PollLiveData(lastLive, lastSignature);
            }
            if (HWND wnd = FindStartWindow()) {
                RunFromWindowThread(wnd, Inject);
            }
            for (int i = 0; i < 20 && !g_unloading; i++) {
                Sleep(100);
            }
        }
        CoUninitialize();
    });
    return TRUE;
}


// THE MOD UNINITIALIZER
// Uninitializes the mod: stops the worker and restores Start.
void Wh_ModUninit() {
    g_unloading = true;
    if (g_worker.joinable()) {
        g_worker.join();
    }
    if (HWND wnd = FindStartWindow()) {
        RunFromWindowThread(wnd, Remove);
    }
}
