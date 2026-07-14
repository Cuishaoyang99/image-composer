#include "common.h"

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include "stb_image.h"
#include "stb_image_write.h"
#include "stb_image_resize2.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstring>
#include <map>
#include <wincodec.h>

namespace {

static const wchar_t* kSupportedExts[] = {
    L".png", L".jpg", L".jpeg", L".jfif", L".webp", L".bmp", L".gif",
    L".tiff", L".tif", L".ico", L".ppm", L".pgm", L".pbm", L".pnm",
};

std::wstring ToLowerExt(const std::wstring& path) {
    wchar_t ext[MAX_PATH]{};
    _wsplitpath_s(path.c_str(), nullptr, 0, nullptr, 0, nullptr, 0, ext, MAX_PATH);
    std::wstring e = ext;
    for (auto& c : e) c = static_cast<wchar_t>(towlower(c));
    return e;
}

uint16_t ReadBE16(const uint8_t* p) {
    return static_cast<uint16_t>((p[0] << 8) | p[1]);
}

uint16_t ReadLE16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0] | (p[1] << 8));
}

int ReadExifOrientation(const std::vector<uint8_t>& data) {
    if (data.size() < 4 || data[0] != 0xFF || data[1] != 0xD8) return 1;
    size_t pos = 2;
    while (pos + 4 < data.size()) {
        if (data[pos] != 0xFF) break;
        const uint8_t marker = data[pos + 1];
        if (marker == 0xDA || marker == 0xD9) break;
        const uint16_t seg_len = ReadBE16(&data[pos + 2]);
        if (seg_len < 2 || pos + 2 + seg_len > data.size()) break;
        if (marker == 0xE1) {
            const size_t hdr = pos + 4;
            if (hdr + 6 <= data.size() &&
                data[hdr] == 'E' && data[hdr + 1] == 'x' &&
                data[hdr + 2] == 'i' && data[hdr + 3] == 'f' &&
                data[hdr + 4] == 0 && data[hdr + 5] == 0) {
                const size_t tiff = hdr + 6;
                if (tiff + 8 > data.size()) return 1;
                const bool le = data[tiff] == 'I';
                const auto rd16 = le ? ReadLE16 : ReadBE16;
                const uint16_t ifd_off = rd16(&data[tiff + 4]);
                const size_t ifd = tiff + ifd_off;
                if (ifd + 2 > data.size()) return 1;
                const uint16_t count = rd16(&data[ifd]);
                for (uint16_t i = 0; i < count; ++i) {
                    const size_t e = ifd + 2 + i * 12;
                    if (e + 12 > data.size()) break;
                    const uint16_t tag = rd16(&data[e]);
                    if (tag == 0x0112) {
                        const uint16_t type = rd16(&data[e + 2]);
                        const uint32_t num = rd16(&data[e + 4]) | (static_cast<uint32_t>(rd16(&data[e + 6])) << 16);
                        if (type == 3 && num >= 1) {
                            const uint16_t val = rd16(&data[e + 8]);
                            if (val >= 1 && val <= 8) return val;
                        }
                    }
                }
            }
        }
        pos += 2 + seg_len;
    }
    return 1;
}

ImageRGBA FlipH(const ImageRGBA& src) {
    ImageRGBA dst;
    dst.width = src.width;
    dst.height = src.height;
    dst.pixels.resize(src.pixels.size());
    for (int y = 0; y < src.height; ++y) {
        for (int x = 0; x < src.width; ++x) {
            const int sx = src.width - 1 - x;
            const int si = (y * src.width + sx) * 4;
            const int di = (y * src.width + x) * 4;
            std::memcpy(&dst.pixels[di], &src.pixels[si], 4);
        }
    }
    return dst;
}

ImageRGBA FlipV(const ImageRGBA& src) {
    ImageRGBA dst;
    dst.width = src.width;
    dst.height = src.height;
    dst.pixels.resize(src.pixels.size());
    for (int y = 0; y < src.height; ++y) {
        const int sy = src.height - 1 - y;
        std::memcpy(&dst.pixels[y * src.width * 4], &src.pixels[sy * src.width * 4],
                    static_cast<size_t>(src.width) * 4);
    }
    return dst;
}

ImageRGBA Rotate90(const ImageRGBA& src) {
    ImageRGBA dst;
    dst.width = src.height;
    dst.height = src.width;
    dst.pixels.resize(static_cast<size_t>(dst.width) * dst.height * 4);
    for (int y = 0; y < src.height; ++y) {
        for (int x = 0; x < src.width; ++x) {
            const int si = (y * src.width + x) * 4;
            const int nx = src.height - 1 - y;
            const int ny = x;
            const int di = (ny * dst.width + nx) * 4;
            std::memcpy(&dst.pixels[di], &src.pixels[si], 4);
        }
    }
    return dst;
}

ImageRGBA Rotate270(const ImageRGBA& src) {
    ImageRGBA dst;
    dst.width = src.height;
    dst.height = src.width;
    dst.pixels.resize(static_cast<size_t>(dst.width) * dst.height * 4);
    for (int y = 0; y < src.height; ++y) {
        for (int x = 0; x < src.width; ++x) {
            const int si = (y * src.width + x) * 4;
            const int nx = y;
            const int ny = src.width - 1 - x;
            const int di = (ny * dst.width + nx) * 4;
            std::memcpy(&dst.pixels[di], &src.pixels[si], 4);
        }
    }
    return dst;
}

ImageRGBA ApplyExifOrientation(ImageRGBA img, int orientation) {
    switch (orientation) {
    case 2: return FlipH(img);
    case 3: {
        auto a = FlipH(img);
        return FlipV(a);
    }
    case 4: return FlipV(img);
    case 5: {
        auto a = Rotate90(img);
        return FlipH(a);
    }
    case 6: return Rotate90(img);
    case 7: {
        auto a = Rotate270(img);
        return FlipH(a);
    }
    case 8: return Rotate270(img);
    default: return img;
    }
}

void BlendPixel(uint8_t* dst, const uint8_t* src, RGBA8 bg) {
    const float a = src[3] / 255.0f;
    if (a >= 1.0f) {
        dst[0] = src[0];
        dst[1] = src[1];
        dst[2] = src[2];
        dst[3] = 255;
    } else if (a <= 0.0f) {
        dst[0] = bg.r;
        dst[1] = bg.g;
        dst[2] = bg.b;
        dst[3] = 255;
    } else {
        dst[0] = static_cast<uint8_t>(src[0] * a + bg.r * (1 - a));
        dst[1] = static_cast<uint8_t>(src[1] * a + bg.g * (1 - a));
        dst[2] = static_cast<uint8_t>(src[2] * a + bg.b * (1 - a));
        dst[3] = 255;
    }
}

void Overlay(ImageRGBA& canvas, const ImageRGBA& piece, int ox, int oy, RGBA8 bg) {
    for (int y = 0; y < piece.height; ++y) {
        const int cy = oy + y;
        if (cy < 0 || cy >= canvas.height) continue;
        for (int x = 0; x < piece.width; ++x) {
            const int cx = ox + x;
            if (cx < 0 || cx >= canvas.width) continue;
            const int si = (y * piece.width + x) * 4;
            const int di = (cy * canvas.width + cx) * 4;
            BlendPixel(&canvas.pixels[di], &piece.pixels[si], bg);
        }
    }
}

ImageRGBA ResizeImage(const ImageRGBA& src, int nw, int nh) {
    ImageRGBA dst;
    dst.width = nw;
    dst.height = nh;
    dst.pixels.resize(static_cast<size_t>(nw) * nh * 4);
    stbir_resize_uint8_linear(src.pixels.data(), src.width, src.height, 0,
                              dst.pixels.data(), nw, nh, 0, STBIR_RGBA);
    return dst;
}

int PaletteColors(PngPalette p) {
    switch (p) {
    case PngPalette::TrueColor: return 0;
    case PngPalette::C256: return 256;
    case PngPalette::C128: return 128;
    case PngPalette::C64: return 64;
    case PngPalette::C32: return 32;
    default: return 0;
    }
}

void Posterize(ImageRGBA& img, int colors) {
    if (colors <= 0) return;
    const int levels = std::max(2, static_cast<int>(std::cbrt(static_cast<double>(colors))));
    const int step = std::max(1, 256 / levels);
    for (size_t i = 0; i + 3 < img.pixels.size(); i += 4) {
        for (int c = 0; c < 3; ++c) {
            int v = img.pixels[i + c];
            v = (v / step) * step + step / 2;
            img.pixels[i + c] = static_cast<uint8_t>(std::min(255, v));
        }
        img.pixels[i + 3] = 255;
    }
}

bool SaveWebpWic(const ImageRGBA& img, const std::wstring& path, int quality, std::wstring& err) {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool com_init = SUCCEEDED(hr);
    if (hr == RPC_E_CHANGED_MODE) hr = S_OK;

    IWICImagingFactory* factory = nullptr;
    hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                          IID_PPV_ARGS(&factory));
    if (FAILED(hr)) {
        if (com_init) CoUninitialize();
        err = L"WEBP 编码器不可用（需要 Windows 10 1809+）。";
        return false;
    }

    IWICBitmap* bitmap = nullptr;
    hr = factory->CreateBitmapFromMemory(
        img.width, img.height, GUID_WICPixelFormat32bppRGBA,
        img.width * 4, static_cast<UINT>(img.pixels.size()),
        const_cast<BYTE*>(img.pixels.data()), &bitmap);
    if (FAILED(hr)) {
        factory->Release();
        if (com_init) CoUninitialize();
        err = L"WEBP 创建位图失败。";
        return false;
    }

    IWICStream* stream = nullptr;
    hr = factory->CreateStream(&stream);
    if (SUCCEEDED(hr)) hr = stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE);
    if (FAILED(hr)) {
        bitmap->Release();
        factory->Release();
        if (com_init) CoUninitialize();
        err = L"WEBP 创建输出流失败。";
        return false;
    }

    IWICBitmapEncoder* encoder = nullptr;
    hr = factory->CreateEncoder(GUID_ContainerFormatWebp, nullptr, &encoder);
    if (FAILED(hr)) {
        stream->Release();
        bitmap->Release();
        factory->Release();
        if (com_init) CoUninitialize();
        err = L"WEBP 编码器不可用。";
        return false;
    }

    hr = encoder->Initialize(stream, WICBitmapEncoderCacheInMemory);
    IWICBitmapFrameEncode* frame = nullptr;
    IPropertyBag2* props = nullptr;
    if (SUCCEEDED(hr)) hr = encoder->CreateNewFrame(&frame, &props);
    if (SUCCEEDED(hr)) hr = frame->Initialize(props);
    if (SUCCEEDED(hr)) hr = frame->WriteSource(bitmap, nullptr);
    if (SUCCEEDED(hr)) hr = frame->Commit();
    if (SUCCEEDED(hr)) hr = encoder->Commit();

    if (props) props->Release();
    if (frame) frame->Release();
    if (encoder) encoder->Release();
    if (stream) stream->Release();
    if (bitmap) bitmap->Release();
    if (factory) factory->Release();
    if (com_init) CoUninitialize();

    if (FAILED(hr)) {
        err = L"WEBP 保存失败。";
        return false;
    }
    (void)quality;
    return true;
}

} // namespace

bool IsImagePath(const std::wstring& path) {
    const auto ext = ToLowerExt(path);
    for (const auto* e : kSupportedExts) {
        if (ext == e) return true;
    }
    return false;
}

bool LoadImageFile(const std::wstring& path, ImageRGBA& out, std::wstring& err) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") != 0 || !f) {
        err = L"读取失败: " + path;
        return false;
    }
    fseek(f, 0, SEEK_END);
    const long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0) {
        fclose(f);
        err = L"文件为空: " + path;
        return false;
    }
    std::vector<uint8_t> data(static_cast<size_t>(sz));
    if (fread(data.data(), 1, data.size(), f) != data.size()) {
        fclose(f);
        err = L"读取失败: " + path;
        return false;
    }
    fclose(f);

    const int orientation = ReadExifOrientation(data);
    const std::string path_u8 = WideToUtf8(path);
    int w = 0, h = 0, comp = 0;
    stbi_uc* px = stbi_load_from_memory(data.data(), static_cast<int>(data.size()), &w, &h, &comp, 4);
    if (!px) {
        err = L"解码失败: " + path;
        return false;
    }

    ImageRGBA img;
    img.width = w;
    img.height = h;
    img.pixels.assign(px, px + static_cast<size_t>(w) * h * 4);
    stbi_image_free(px);
    out = ApplyExifOrientation(std::move(img), orientation);
    return true;
}

bool MergeImages(const std::vector<ImageRGBA>& images, bool horizontal, int gap_px,
                 RGBA8 bg, ImageRGBA& out, std::wstring& err) {
    if (images.empty()) {
        err = L"没有图片可合成";
        return false;
    }
    const int gap = std::max(0, gap_px);

    if (horizontal) {
        int total_w = gap * (static_cast<int>(images.size()) - 1);
        int max_h = 0;
        for (const auto& im : images) {
            total_w += im.width;
            max_h = std::max(max_h, im.height);
        }
        ImageRGBA canvas;
        canvas.width = total_w;
        canvas.height = max_h;
        canvas.pixels.assign(static_cast<size_t>(total_w) * max_h * 4, 0);
        for (int y = 0; y < max_h; ++y) {
            for (int x = 0; x < total_w; ++x) {
                const int i = (y * total_w + x) * 4;
                canvas.pixels[i] = bg.r;
                canvas.pixels[i + 1] = bg.g;
                canvas.pixels[i + 2] = bg.b;
                canvas.pixels[i + 3] = 255;
            }
        }
        int x = 0;
        for (const auto& im : images) {
            const int y = (max_h - im.height) / 2;
            Overlay(canvas, im, x, y, bg);
            x += im.width + gap;
        }
        out = std::move(canvas);
    } else {
        int max_w = 0;
        int total_h = gap * (static_cast<int>(images.size()) - 1);
        for (const auto& im : images) {
            max_w = std::max(max_w, im.width);
            total_h += im.height;
        }
        ImageRGBA canvas;
        canvas.width = max_w;
        canvas.height = total_h;
        canvas.pixels.assign(static_cast<size_t>(max_w) * total_h * 4, 0);
        for (int y = 0; y < total_h; ++y) {
            for (int x = 0; x < max_w; ++x) {
                const int i = (y * max_w + x) * 4;
                canvas.pixels[i] = bg.r;
                canvas.pixels[i + 1] = bg.g;
                canvas.pixels[i + 2] = bg.b;
                canvas.pixels[i + 3] = 255;
            }
        }
        int y = 0;
        for (const auto& im : images) {
            const int x = (max_w - im.width) / 2;
            Overlay(canvas, im, x, y, bg);
            y += im.height + gap;
        }
        out = std::move(canvas);
    }
    return true;
}

bool ScaleToMaxSide(ImageRGBA& img, int max_side) {
    if (max_side <= 0) return true;
    const int m = std::max(img.width, img.height);
    if (m <= max_side) return true;
    const float scale = static_cast<float>(max_side) / m;
    const int nw = std::max(1, static_cast<int>(std::lround(img.width * scale)));
    const int nh = std::max(1, static_cast<int>(std::lround(img.height * scale)));
    img = ResizeImage(img, nw, nh);
    return true;
}

std::wstring PathWithFormatExtension(const std::wstring& path, ExportFormat fmt) {
    wchar_t drive[_MAX_DRIVE], dir[_MAX_DIR], fname[_MAX_FNAME], ext[_MAX_EXT];
    _wsplitpath_s(path.c_str(), drive, _MAX_DRIVE, dir, _MAX_DIR, fname, _MAX_FNAME, ext, _MAX_EXT);
    const wchar_t* new_ext = L".jpg";
    switch (fmt) {
    case ExportFormat::Jpeg: new_ext = L".jpg"; break;
    case ExportFormat::Png: new_ext = L".png"; break;
    case ExportFormat::Webp: new_ext = L".webp"; break;
    }
    std::wstring out = std::wstring(drive) + dir + fname + new_ext;
    return out;
}

bool SaveWithCompression(const ImageRGBA& img, const std::wstring& path,
                         const SaveOptions& opts, std::wstring& err) {
    ImageRGBA work = img;
    const int pal = PaletteColors(opts.png_palette);
    if (pal > 0) Posterize(work, pal);

    const std::string path_u8 = WideToUtf8(path);
    switch (opts.format) {
    case ExportFormat::Jpeg: {
        std::vector<uint8_t> rgb(static_cast<size_t>(work.width) * work.height * 3);
        for (int y = 0; y < work.height; ++y) {
            for (int x = 0; x < work.width; ++x) {
                const int si = (y * work.width + x) * 4;
                const int di = (y * work.width + x) * 3;
                rgb[di] = work.pixels[si];
                rgb[di + 1] = work.pixels[si + 1];
                rgb[di + 2] = work.pixels[si + 2];
            }
        }
        const int q = std::clamp(opts.jpeg_quality, 1, 100);
        if (!stbi_write_jpg(path_u8.c_str(), work.width, work.height, 3, rgb.data(), q)) {
            err = L"JPEG 保存失败。";
            return false;
        }
        return true;
    }
    case ExportFormat::Png: {
        stbi_write_png_compression_level = std::clamp(opts.png_level, 0, 9);
        if (!stbi_write_png(path_u8.c_str(), work.width, work.height, 4, work.pixels.data(), work.width * 4)) {
            err = L"PNG 保存失败。";
            return false;
        }
        return true;
    }
    case ExportFormat::Webp:
        return SaveWebpWic(work, path, std::clamp(opts.webp_quality, 1, 100), err);
    }
    err = L"未知格式。";
    return false;
}
