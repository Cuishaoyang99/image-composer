#pragma once

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shlwapi.h>
#include <cstdint>
#include <string>
#include <vector>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "uuid.lib")

// Main window controls
#define IDC_LIST_PATHS   1001
#define IDC_BTN_ADD      1002
#define IDC_BTN_REMOVE   1003
#define IDC_BTN_UP       1004
#define IDC_BTN_DOWN     1005
#define IDC_BTN_CLEAR    1006
#define IDC_RADIO_H      1007
#define IDC_RADIO_V      1008
#define IDC_EDIT_GAP     1009
#define IDC_BTN_BGCOLOR  1010
#define IDC_STATIC_STATUS 1011
#define IDC_BTN_MERGE    1012
#define IDC_BTN_EXPORT   1013
#define IDC_GROUP_LIST   1014
#define IDC_GROUP_OPT    1015
#define IDC_GAP_LABEL    1016

// Export dialog controls
#define IDC_EXPORT_FMT       2001
#define IDC_EXPORT_SCALE_CHK 2002
#define IDC_EXPORT_MAXSIDE   2003
#define IDC_EXPORT_JPEG      2004
#define IDC_EXPORT_JPEG_VAL  2005
#define IDC_EXPORT_WEBP      2006
#define IDC_EXPORT_WEBP_VAL  2007
#define IDC_EXPORT_PNG       2008
#define IDC_EXPORT_PNG_VAL   2009
#define IDC_EXPORT_PNG_PAL   2010
#define IDC_EXPORT_SAVE      2011
#define IDC_EXPORT_CLOSE     2012
#define IDC_EXPORT_SIZE      2013

struct RGBA8 {
    uint8_t r, g, b, a;
};

struct ImageRGBA {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> pixels; // RGBA8 row-major

    bool empty() const { return width <= 0 || height <= 0 || pixels.empty(); }
};

enum class ExportFormat { Jpeg, Png, Webp };

enum class PngPalette { TrueColor, C256, C128, C64, C32 };

struct SaveOptions {
    ExportFormat format = ExportFormat::Jpeg;
    int jpeg_quality = 100;
    int webp_quality = 100;
    int png_level = 0;
    PngPalette png_palette = PngPalette::TrueColor;
};

std::wstring Utf8ToWide(const std::string& s);
std::string WideToUtf8(const std::wstring& s);
void ShowError(HWND owner, const std::wstring& msg);
void ShowInfo(HWND owner, const std::wstring& msg);

bool IsImagePath(const std::wstring& path);
bool LoadImageFile(const std::wstring& path, ImageRGBA& out, std::wstring& err);
bool MergeImages(const std::vector<ImageRGBA>& images, bool horizontal, int gap_px,
                 RGBA8 bg, ImageRGBA& out, std::wstring& err);
bool ScaleToMaxSide(ImageRGBA& img, int max_side);
bool SaveWithCompression(const ImageRGBA& img, const std::wstring& path,
                         const SaveOptions& opts, std::wstring& err);
std::wstring PathWithFormatExtension(const std::wstring& path, ExportFormat fmt);

INT_PTR ShowExportDialog(HWND owner, const ImageRGBA& source);
