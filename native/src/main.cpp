#include "common.h"

#include <algorithm>
#include <sstream>

namespace {

struct AppState {
    std::vector<std::wstring> paths;
    bool horizontal = true;
    int gap = 16;
    COLORREF bg_color = RGB(255, 255, 255);
    std::wstring status = L"请先添加图片，点击「一键合成」。";
    ImageRGBA merged;
    bool has_merged = false;
};

AppState g_app;
HWND g_hwnd = nullptr;
HWND g_list = nullptr;
HWND g_status = nullptr;
HFONT g_font = nullptr;

constexpr int kMargin = 10;
constexpr int kBtnH = 26;
constexpr int kGap = 8;

HFONT CreateUiFont() {
    return CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
}

void SetChildFont(HWND hwnd) {
    if (g_font) SendMessageW(hwnd, WM_SETFONT, reinterpret_cast<WPARAM>(g_font), TRUE);
}

void RefreshListSelection() {
    const int count = static_cast<int>(g_app.paths.size());
    for (int i = 0; i < count; ++i) {
        if (ListBox_GetSel(g_list, i) > 0) continue;
    }
}

void RefreshListContent() {
    SendMessageW(g_list, LB_RESETCONTENT, 0, 0);
    for (const auto& p : g_app.paths) {
        SendMessageW(g_list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(p.c_str()));
    }
}

std::vector<int> GetSelectedIndices() {
    std::vector<int> sel;
    const int count = static_cast<int>(g_app.paths.size());
    for (int i = 0; i < count; ++i) {
        if (ListBox_GetSel(g_list, i) > 0) sel.push_back(i);
    }
    return sel;
}

void LayoutControls(HWND hwnd, int cw, int ch) {
    const int list_top = kMargin + 18;
    const int list_h = std::max(160, ch - 252);
    const int btn_y = list_top + list_h + kGap;
    const int opt_y = btn_y + kBtnH + kGap + 4;
    const int opt_h = 78;
    const int status_y = opt_y + opt_h + 8;
    const int action_y = status_y + 24;

    MoveWindow(GetDlgItem(hwnd, IDC_GROUP_LIST), kMargin, kMargin, cw - 2 * kMargin, list_h + 24, TRUE);
    MoveWindow(g_list, kMargin + 8, list_top, cw - 2 * kMargin - 16, list_h, TRUE);

    int x = kMargin;
    const int btns[] = {IDC_BTN_ADD, IDC_BTN_REMOVE, IDC_BTN_UP, IDC_BTN_DOWN, IDC_BTN_CLEAR};
    for (int id : btns) {
        HWND b = GetDlgItem(hwnd, id);
        RECT r{};
        GetWindowRect(b, &r);
        const int w = r.right - r.left;
        MoveWindow(b, x, btn_y, w, kBtnH, TRUE);
        x += w + 6;
    }

    MoveWindow(GetDlgItem(hwnd, IDC_GROUP_OPT), kMargin, opt_y, cw - 2 * kMargin, opt_h, TRUE);
    // 第一行：横向 / 纵向
    MoveWindow(GetDlgItem(hwnd, IDC_RADIO_H), kMargin + 12, opt_y + 22, 100, 20, TRUE);
    MoveWindow(GetDlgItem(hwnd, IDC_RADIO_V), kMargin + 120, opt_y + 22, 100, 20, TRUE);
    // 第二行：间距 + 背景色
    MoveWindow(GetDlgItem(hwnd, IDC_GAP_LABEL), kMargin + 12, opt_y + 50, 130, 20, TRUE);
    MoveWindow(GetDlgItem(hwnd, IDC_EDIT_GAP), kMargin + 148, opt_y + 48, 60, 22, TRUE);
    MoveWindow(GetDlgItem(hwnd, IDC_BTN_BGCOLOR), kMargin + 220, opt_y + 44, 110, kBtnH, TRUE);

    MoveWindow(g_status, kMargin, status_y, cw - 2 * kMargin, 20, TRUE);
    MoveWindow(GetDlgItem(hwnd, IDC_BTN_MERGE), kMargin, action_y, 90, kBtnH, TRUE);
    MoveWindow(GetDlgItem(hwnd, IDC_BTN_EXPORT), kMargin + 98, action_y, 90, kBtnH, TRUE);
}

void AddFiles(HWND hwnd) {
    wchar_t file_buffer[65536] = L"";
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = L"常见图片\0*.png;*.jpg;*.jpeg;*.webp;*.bmp;*.gif;*.tif;*.tiff\0全部\0*.*\0\0";
    ofn.lpstrFile = file_buffer;
    ofn.nMaxFile = static_cast<DWORD>(std::size(file_buffer));
    ofn.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    ofn.lpstrTitle = L"选择图片";
    if (!GetOpenFileNameW(&ofn)) return;

    // 单选时 buffer = "完整路径\0"；多选时 buffer = "目录\0文件1\0文件2\0\0"
    wchar_t* dir = file_buffer;
    wchar_t* name = dir + wcslen(dir) + 1;

    auto try_add = [&](const std::wstring& full) {
        if (!IsImagePath(full)) {
            ShowError(hwnd, L"不支持的扩展名: " + full);
            return;
        }
        if (std::find(g_app.paths.begin(), g_app.paths.end(), full) == g_app.paths.end())
            g_app.paths.push_back(full);
    };

    if (*name == L'\0') {
        try_add(dir);
    } else {
        std::wstring folder = dir;
        for (wchar_t* p = name; *p; p += wcslen(p) + 1) {
            std::wstring full = folder;
            if (!full.empty() && full.back() != L'\\') full += L'\\';
            full += p;
            try_add(full);
        }
    }
    RefreshListContent();
}

void RemoveSelected(HWND hwnd) {
    auto sel = GetSelectedIndices();
    if (sel.empty()) return;
    std::sort(sel.rbegin(), sel.rend());
    for (int i : sel) {
        if (i >= 0 && i < static_cast<int>(g_app.paths.size())) g_app.paths.erase(g_app.paths.begin() + i);
    }
    RefreshListContent();
}

void MoveSelected(int delta, HWND hwnd) {
    auto sel = GetSelectedIndices();
    if (sel.size() != 1) {
        ShowError(hwnd, L"请选中一张图片进行上移/下移。");
        return;
    }
    const int i = sel[0];
    const int j = i + delta;
    if (j < 0 || j >= static_cast<int>(g_app.paths.size())) return;
    std::swap(g_app.paths[i], g_app.paths[j]);
    RefreshListContent();
    ListBox_SetSel(g_list, TRUE, j);
}

void ClearAll() {
    g_app.paths.clear();
    g_app.has_merged = false;
    g_app.merged = ImageRGBA{};
    g_app.status = L"请先添加图片，点击「一键合成」。";
    RefreshListContent();
    SetWindowTextW(g_status, g_app.status.c_str());
}

void PickBgColor(HWND hwnd) {
    static COLORREF custom[16]{};
    CHOOSECOLORW cc{};
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = hwnd;
    cc.rgbResult = g_app.bg_color;
    cc.lpCustColors = custom;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (ChooseColorW(&cc)) g_app.bg_color = cc.rgbResult;
}

void DoMerge(HWND hwnd) {
    if (g_app.paths.empty()) {
        ShowError(hwnd, L"请先添加至少一张图片。");
        return;
    }
    wchar_t gap_buf[32]{};
    GetDlgItemTextW(hwnd, IDC_EDIT_GAP, gap_buf, 32);
    const int gap = _wtoi(gap_buf);

    std::vector<ImageRGBA> images;
    for (const auto& p : g_app.paths) {
        ImageRGBA img;
        std::wstring err;
        if (!LoadImageFile(p, img, err)) {
            ShowError(hwnd, err);
            return;
        }
        images.push_back(std::move(img));
    }

    RGBA8 bg{
        GetRValue(g_app.bg_color),
        GetGValue(g_app.bg_color),
        GetBValue(g_app.bg_color),
        255,
    };

    ImageRGBA merged;
    std::wstring err;
    if (!MergeImages(images, g_app.horizontal, gap, bg, merged, err)) {
        ShowError(hwnd, err);
        return;
    }
    g_app.merged = std::move(merged);
    g_app.has_merged = true;
    std::wstringstream ss;
    ss << L"已合成 " << g_app.merged.width << L"×" << g_app.merged.height
       << L" 像素。请点击「导出保存…」选择格式与压缩后保存（可多次导出）。";
    g_app.status = ss.str();
    SetWindowTextW(g_status, g_app.status.c_str());
}

void CreateMainControls(HWND hwnd) {
    g_font = CreateUiFont();

    CreateWindowW(L"BUTTON", L"图片列表（自上而下或从左到右顺序）", WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                  0, 0, 100, 100, hwnd, reinterpret_cast<HMENU>(IDC_GROUP_LIST), nullptr, nullptr);

    g_list = CreateWindowW(L"LISTBOX", nullptr,
                           WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_BORDER | LBS_NOTIFY | LBS_EXTENDEDSEL | LBS_NOINTEGRALHEIGHT,
                           0, 0, 100, 100, hwnd, reinterpret_cast<HMENU>(IDC_LIST_PATHS), nullptr, nullptr);

    const struct { int id; const wchar_t* text; int w; } btns[] = {
        {IDC_BTN_ADD, L"添加图片…", 90},
        {IDC_BTN_REMOVE, L"移除选中", 80},
        {IDC_BTN_UP, L"上移", 60},
        {IDC_BTN_DOWN, L"下移", 60},
        {IDC_BTN_CLEAR, L"清空", 60},
    };
    for (const auto& b : btns) {
        HWND h = CreateWindowW(L"BUTTON", b.text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                               0, 0, b.w, kBtnH, hwnd, reinterpret_cast<HMENU>(b.id), nullptr, nullptr);
        SetChildFont(h);
    }

    CreateWindowW(L"BUTTON", L"合成选项", WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                  0, 0, 100, 100, hwnd, reinterpret_cast<HMENU>(IDC_GROUP_OPT), nullptr, nullptr);

    HWND rh = CreateWindowW(L"BUTTON", L"横向拼接", WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON | WS_GROUP,
                            0, 0, 100, 20, hwnd, reinterpret_cast<HMENU>(IDC_RADIO_H), nullptr, nullptr);
    HWND rv = CreateWindowW(L"BUTTON", L"纵向拼接", WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON,
                            0, 0, 100, 20, hwnd, reinterpret_cast<HMENU>(IDC_RADIO_V), nullptr, nullptr);
    SendMessageW(rh, BM_SETCHECK, BST_CHECKED, 0);

    CreateWindowW(L"STATIC", L"图片间距（像素）:", WS_CHILD | WS_VISIBLE | SS_LEFT,
                  0, 0, 130, 20, hwnd, reinterpret_cast<HMENU>(IDC_GAP_LABEL), nullptr, nullptr);
    HWND gap = CreateWindowW(L"EDIT", L"16", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_NUMBER,
                             0, 0, 60, 22, hwnd, reinterpret_cast<HMENU>(IDC_EDIT_GAP), nullptr, nullptr);

    HWND bgbtn = CreateWindowW(L"BUTTON", L"留白背景色…", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                               0, 0, 110, kBtnH, hwnd, reinterpret_cast<HMENU>(IDC_BTN_BGCOLOR), nullptr, nullptr);

    g_status = CreateWindowW(L"STATIC", g_app.status.c_str(), WS_CHILD | WS_VISIBLE,
                             0, 0, 100, 20, hwnd, reinterpret_cast<HMENU>(IDC_STATIC_STATUS), nullptr, nullptr);

    HWND merge = CreateWindowW(L"BUTTON", L"一键合成", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                               0, 0, 90, kBtnH, hwnd, reinterpret_cast<HMENU>(IDC_BTN_MERGE), nullptr, nullptr);
    HWND export_btn = CreateWindowW(L"BUTTON", L"导出保存…", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                    0, 0, 90, kBtnH, hwnd, reinterpret_cast<HMENU>(IDC_BTN_EXPORT), nullptr, nullptr);

    for (HWND child : {g_list, rh, rv, gap, bgbtn, g_status, merge, export_btn,
                       GetDlgItem(hwnd, IDC_GROUP_LIST), GetDlgItem(hwnd, IDC_GROUP_OPT),
                       GetDlgItem(hwnd, IDC_GAP_LABEL)}) {
        if (child) SetChildFont(child);
    }
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE:
        g_hwnd = hwnd;
        CreateMainControls(hwnd);
        return 0;
    case WM_SIZE: {
        const int cw = LOWORD(lParam);
        const int ch = HIWORD(lParam);
        LayoutControls(hwnd, cw, ch);
        return 0;
    }
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDC_BTN_ADD: AddFiles(hwnd); break;
        case IDC_BTN_REMOVE: RemoveSelected(hwnd); break;
        case IDC_BTN_UP: MoveSelected(-1, hwnd); break;
        case IDC_BTN_DOWN: MoveSelected(1, hwnd); break;
        case IDC_BTN_CLEAR: ClearAll(); break;
        case IDC_BTN_BGCOLOR: PickBgColor(hwnd); break;
        case IDC_RADIO_H: g_app.horizontal = true; break;
        case IDC_RADIO_V: g_app.horizontal = false; break;
        case IDC_BTN_MERGE: DoMerge(hwnd); break;
        case IDC_BTN_EXPORT:
            if (!g_app.has_merged) ShowError(hwnd, L"请先点击「一键合成」。");
            else ShowExportDialog(hwnd, g_app.merged);
            break;
        }
        return 0;
    case WM_DESTROY:
        if (g_font) DeleteObject(g_font);
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

} // namespace

int APIENTRY wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int show) {
    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES | ICC_BAR_CLASSES};
    InitCommonControlsEx(&icc);

    const wchar_t* cls = L"ImageComposerMainWnd";
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_3DFACE + 1);
    wc.lpszClassName = cls;
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(0, cls, L"图片合成工具", WS_OVERLAPPEDWINDOW,
                                CW_USEDEFAULT, CW_USEDEFAULT, 720, 520,
                                nullptr, nullptr, hInst, nullptr);
    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}
