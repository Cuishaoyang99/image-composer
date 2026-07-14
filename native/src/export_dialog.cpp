#include "common.h"

#include <commctrl.h>
#include <sstream>

namespace {

struct ExportDlgState {
    ImageRGBA source;
};

ExportDlgState g_exp;
HWND g_dlg = nullptr;
HWND g_owner = nullptr;
HFONT g_font = nullptr;
bool g_modal_done = false;

void UpdateSliderLabel(int slider_id, int label_id) {
    const int pos = static_cast<int>(SendMessageW(GetDlgItem(g_dlg, slider_id), TBM_GETPOS, 0, 0));
    SetDlgItemInt(g_dlg, label_id, pos, FALSE);
}

void InitComboItems(int id, const std::vector<std::wstring>& items, int sel) {
    HWND cb = GetDlgItem(g_dlg, id);
    SendMessageW(cb, CB_RESETCONTENT, 0, 0);
    for (const auto& s : items) SendMessageW(cb, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s.c_str()));
    SendMessageW(cb, CB_SETCURSEL, sel, 0);
}

void SetUiFont(HWND hwnd) {
    if (g_font) SendMessageW(hwnd, WM_SETFONT, reinterpret_cast<WPARAM>(g_font), TRUE);
}

void CreateExportControls(HWND dlg) {
    auto mk = [&](const wchar_t* cls_name, const wchar_t* text, DWORD style, int id, int x, int y, int w, int h) {
        HWND ctrl = CreateWindowW(cls_name, text, style | WS_CHILD | WS_VISIBLE, x, y, w, h, dlg,
                                  reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                  GetModuleHandleW(nullptr), nullptr);
        SetUiFont(ctrl);
        return ctrl;
    };

    mk(L"STATIC", L"", SS_LEFT, IDC_EXPORT_SIZE, 12, 12, 520, 18);

    mk(L"STATIC", L"导出格式:", SS_LEFT, 0, 12, 38, 80, 18);
    mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, IDC_EXPORT_FMT, 100, 34, 100, 24);

    mk(L"BUTTON", L"导出前限制最长边（像素）", BS_AUTOCHECKBOX | WS_TABSTOP, IDC_EXPORT_SCALE_CHK, 12, 66, 200, 18);
    mk(L"EDIT", L"2048", WS_BORDER | ES_NUMBER | WS_TABSTOP, IDC_EXPORT_MAXSIDE, 220, 64, 60, 22);
    mk(L"STATIC", L"（勾选后填 0 表示不缩放）", SS_LEFT, 0, 290, 64, 200, 18);

    mk(L"STATIC", L"JPEG 质量 (1–100):", SS_LEFT, 0, 12, 96, 140, 18);
    mk(TRACKBAR_CLASSW, L"", TBS_HORZ | WS_TABSTOP, IDC_EXPORT_JPEG, 160, 90, 200, 24);
    mk(L"STATIC", L"100", SS_LEFT, IDC_EXPORT_JPEG_VAL, 370, 96, 40, 18);

    mk(L"STATIC", L"WEBP 质量 (1–100):", SS_LEFT, 0, 12, 126, 140, 18);
    mk(TRACKBAR_CLASSW, L"", TBS_HORZ | WS_TABSTOP, IDC_EXPORT_WEBP, 160, 120, 200, 24);
    mk(L"STATIC", L"100", SS_LEFT, IDC_EXPORT_WEBP_VAL, 370, 126, 40, 18);

    mk(L"STATIC", L"PNG zlib (0–9，9 压缩最大):", SS_LEFT, 0, 12, 156, 180, 18);
    mk(TRACKBAR_CLASSW, L"", TBS_HORZ | WS_TABSTOP, IDC_EXPORT_PNG, 200, 150, 160, 24);
    mk(L"STATIC", L"0", SS_LEFT, IDC_EXPORT_PNG_VAL, 370, 156, 40, 18);

    mk(L"STATIC",
       L"提示：0 为 zlib 不压缩（默认）；1–9 数值越大压缩率越高，9 为 zlib 压缩最大、保存更慢。",
       SS_LEFT, 0, 12, 184, 520, 36);

    mk(L"STATIC", L"PNG 颜色模式:", SS_LEFT, 0, 12, 228, 100, 18);
    mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, IDC_EXPORT_PNG_PAL, 120, 224, 100, 24);
    mk(L"STATIC", L"（真彩色仅 zlib，体积大；选「256色」等可明显缩小 PNG）",
       SS_LEFT, 0, 12, 254, 520, 36);

    mk(L"BUTTON", L"选择路径并保存…", BS_DEFPUSHBUTTON | WS_TABSTOP, IDC_EXPORT_SAVE, 12, 302, 130, 28);
    mk(L"BUTTON", L"关闭", BS_PUSHBUTTON | WS_TABSTOP, IDC_EXPORT_CLOSE, 152, 302, 80, 28);

    std::wstringstream ss;
    ss << L"当前合成图尺寸：" << g_exp.source.width << L" × " << g_exp.source.height << L" 像素";
    SetDlgItemTextW(dlg, IDC_EXPORT_SIZE, ss.str().c_str());

    InitComboItems(IDC_EXPORT_FMT, {L"JPEG", L"PNG", L"WEBP"}, 0);
    InitComboItems(IDC_EXPORT_PNG_PAL, {L"真彩色", L"256色", L"128色", L"64色", L"32色"}, 0);

    auto setup = [&](int id, int minv, int maxv, int val) {
        HWND tb = GetDlgItem(dlg, id);
        SendMessageW(tb, TBM_SETRANGE, TRUE, MAKELPARAM(minv, maxv));
        SendMessageW(tb, TBM_SETPOS, TRUE, val);
    };
    setup(IDC_EXPORT_JPEG, 1, 100, 100);
    setup(IDC_EXPORT_WEBP, 1, 100, 100);
    setup(IDC_EXPORT_PNG, 0, 9, 0);
    UpdateSliderLabel(IDC_EXPORT_JPEG, IDC_EXPORT_JPEG_VAL);
    UpdateSliderLabel(IDC_EXPORT_WEBP, IDC_EXPORT_WEBP_VAL);
    UpdateSliderLabel(IDC_EXPORT_PNG, IDC_EXPORT_PNG_VAL);
}

void SaveExport() {
    wchar_t filter[] = L"JPEG 图片\0*.jpg\0PNG 图片\0*.png\0WEBP 图片\0*.webp\0\0";
    wchar_t file[MAX_PATH] = L"";
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_dlg;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    ofn.lpstrTitle = L"保存合成图";
    ofn.lpstrDefExt = L"jpg";
    ofn.nFilterIndex = 1;

    if (!GetSaveFileNameW(&ofn)) return;

    const int fmt = static_cast<int>(SendMessageW(GetDlgItem(g_dlg, IDC_EXPORT_FMT), CB_GETCURSEL, 0, 0));
    ExportFormat format = fmt == 1 ? ExportFormat::Png : (fmt == 2 ? ExportFormat::Webp : ExportFormat::Jpeg);

    ImageRGBA img = g_exp.source;
    if (IsDlgButtonChecked(g_dlg, IDC_EXPORT_SCALE_CHK) == BST_CHECKED) {
        const int max_side = GetDlgItemInt(g_dlg, IDC_EXPORT_MAXSIDE, nullptr, FALSE);
        if (max_side > 0) ScaleToMaxSide(img, max_side);
    }

    SaveOptions opts;
    opts.format = format;
    opts.jpeg_quality = static_cast<int>(SendMessageW(GetDlgItem(g_dlg, IDC_EXPORT_JPEG), TBM_GETPOS, 0, 0));
    opts.webp_quality = static_cast<int>(SendMessageW(GetDlgItem(g_dlg, IDC_EXPORT_WEBP), TBM_GETPOS, 0, 0));
    opts.png_level = static_cast<int>(SendMessageW(GetDlgItem(g_dlg, IDC_EXPORT_PNG), TBM_GETPOS, 0, 0));
    opts.png_palette = static_cast<PngPalette>(
        SendMessageW(GetDlgItem(g_dlg, IDC_EXPORT_PNG_PAL), CB_GETCURSEL, 0, 0));

    const std::wstring out = PathWithFormatExtension(file, format);
    std::wstring err;
    if (!SaveWithCompression(img, out, opts, err)) {
        ShowError(g_dlg, err);
        return;
    }

    WIN32_FILE_ATTRIBUTE_DATA fad{};
    std::wstringstream ss;
    ss << L"已按「" << (format == ExportFormat::Jpeg ? L"JPEG" : format == ExportFormat::Png ? L"PNG" : L"WEBP")
       << L"」保存:\n" << out;
    if (GetFileAttributesExW(out.c_str(), GetFileExInfoStandard, &fad)) {
        const double mb = static_cast<double>(fad.nFileSizeLow) / (1024.0 * 1024.0);
        ss << L"\n大小约 " << mb << L" MB";
    }
    ShowInfo(g_owner, ss.str());
}

LRESULT CALLBACK ExportWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE:
        g_dlg = hwnd;
        g_font = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                             DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
        CreateExportControls(hwnd);
        return 0;
    case WM_HSCROLL:
        UpdateSliderLabel(IDC_EXPORT_JPEG, IDC_EXPORT_JPEG_VAL);
        UpdateSliderLabel(IDC_EXPORT_WEBP, IDC_EXPORT_WEBP_VAL);
        UpdateSliderLabel(IDC_EXPORT_PNG, IDC_EXPORT_PNG_VAL);
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDC_EXPORT_SAVE: SaveExport(); return 0;
        case IDC_EXPORT_CLOSE: g_modal_done = true; DestroyWindow(hwnd); return 0;
        }
        break;
    case WM_CLOSE:
        g_modal_done = true;
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        if (g_font) DeleteObject(g_font);
        g_font = nullptr;
        g_dlg = nullptr;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace

INT_PTR ShowExportDialog(HWND owner, const ImageRGBA& source) {
    g_exp = ExportDlgState{};
    g_exp.source = source;
    g_owner = owner;
    g_modal_done = false;

    static bool registered = false;
    const wchar_t* cls = L"ImageComposerExportDlg";
    if (!registered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = ExportWndProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_3DFACE + 1);
        wc.lpszClassName = cls;
        RegisterClassExW(&wc);
        registered = true;
    }

    const int dlg_w = 560;
    const int dlg_h = 400;
    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME, cls, L"导出：格式与压缩",
                               WS_POPUP | WS_CAPTION | WS_SYSMENU,
                               (GetSystemMetrics(SM_CXSCREEN) - dlg_w) / 2,
                               (GetSystemMetrics(SM_CYSCREEN) - dlg_h) / 2,
                               dlg_w, dlg_h, owner, nullptr, GetModuleHandleW(nullptr), nullptr);

    EnableWindow(owner, FALSE);
    ShowWindow(dlg, SW_SHOW);
    UpdateWindow(dlg);

    MSG msg{};
    while (!g_modal_done && GetMessageW(&msg, nullptr, 0, 0)) {
        if (IsDialogMessageW(dlg, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    EnableWindow(owner, TRUE);
    SetForegroundWindow(owner);
    return 0;
}
