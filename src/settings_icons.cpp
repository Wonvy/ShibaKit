#include "settings_icons.h"
#include "quick_icons.h"
#include <shellapi.h>
#include <shlwapi.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <cstdlib>

namespace settings_web {
namespace {
using Microsoft::WRL::ComPtr;

ComPtr<IWICImagingFactory> createWicFactory() {
  ComPtr<IWICImagingFactory> factory;
  if (FAILED(CoCreateInstance(CLSID_WICImagingFactory2, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)))) {
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory));
  }
  return factory;
}

HICON extractLocationIcon(std::wstring specification, int size) {
  if (specification.empty()) return nullptr;
  int index = 0;
  if (const auto comma = specification.rfind(L','); comma != std::wstring::npos) {
    wchar_t *end = nullptr;
    index = static_cast<int>(wcstol(specification.c_str() + comma + 1, &end, 10));
    if (end && *end == L'\0') specification.resize(comma);
  }
  if (specification.size() > 1 && specification.front() == L'"' && specification.back() == L'"')
    specification = specification.substr(1, specification.size() - 2);
  if (specification.size() > 1 && specification.front() == L'@')
    specification.erase(specification.begin());
  wchar_t expanded[MAX_PATH]{};
  const auto length = ExpandEnvironmentStringsW(specification.c_str(), expanded, ARRAYSIZE(expanded));
  if (!length || length > ARRAYSIZE(expanded)) return nullptr;
  HICON icon = nullptr;
  PrivateExtractIconsW(expanded, index, size, size, &icon, nullptr, 1, 0);
  return icon;
}

} // namespace

std::vector<BYTE> encodeIconPng(HICON icon, int targetSize) {
  if (!icon) return {};
  auto factory = createWicFactory();
  if (!factory) return {};

  ComPtr<IWICBitmap> bitmap;
  if (FAILED(factory->CreateBitmapFromHICON(icon, &bitmap)) || !bitmap) return {};

  UINT width = 0, height = 0;
  if (FAILED(bitmap->GetSize(&width, &height)) || !width || !height) return {};

  ComPtr<IWICBitmapSource> source = bitmap;
  if (targetSize > 0 && (width != static_cast<UINT>(targetSize) || height != static_cast<UINT>(targetSize))) {
    ComPtr<IWICBitmapScaler> scaler;
    if (SUCCEEDED(factory->CreateBitmapScaler(&scaler)) &&
        SUCCEEDED(scaler->Initialize(bitmap.Get(), static_cast<UINT>(targetSize), static_cast<UINT>(targetSize),
                                     WICBitmapInterpolationModeFant))) {
      source = scaler;
    }
  }

  ComPtr<IStream> stream;
  if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) || !stream) return {};

  ComPtr<IWICBitmapEncoder> encoder;
  if (FAILED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) || !encoder) return {};
  if (FAILED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache))) return {};

  ComPtr<IWICBitmapFrameEncode> frame;
  if (FAILED(encoder->CreateNewFrame(&frame, nullptr)) || !frame) return {};
  if (FAILED(frame->Initialize(nullptr))) return {};

  WICPixelFormatGUID pixelFormat = GUID_WICPixelFormat32bppBGRA;
  frame->SetPixelFormat(&pixelFormat);
  if (FAILED(frame->WriteSource(source.Get(), nullptr))) return {};
  if (FAILED(frame->Commit())) return {};
  if (FAILED(encoder->Commit())) return {};

  STATSTG stats{};
  if (FAILED(stream->Stat(&stats, STATFLAG_NONAME)) || stats.cbSize.QuadPart == 0 ||
      stats.cbSize.QuadPart > 4 * 1024 * 1024) {
    return {};
  }

  LARGE_INTEGER zero{};
  if (FAILED(stream->Seek(zero, STREAM_SEEK_SET, nullptr))) return {};
  std::vector<BYTE> png(static_cast<size_t>(stats.cbSize.QuadPart));
  ULONG read = 0;
  if (FAILED(stream->Read(png.data(), static_cast<ULONG>(png.size()), &read)) || read != png.size()) return {};
  return png;
}

void IconStore::put(const std::wstring &key, std::vector<BYTE> png) {
  if (key.empty() || png.empty()) return;
  std::lock_guard lock(mutex_);
  items_.insert_or_assign(key, std::move(png));
}

std::optional<std::vector<BYTE>> IconStore::get(std::wstring_view key) const {
  std::lock_guard lock(mutex_);
  if (auto it = items_.find(key); it != items_.end()) return it->second;
  return std::nullopt;
}

bool IconStore::contains(std::wstring_view key) const {
  std::lock_guard lock(mutex_);
  return items_.find(key) != items_.end();
}

void IconStore::clearPrefix(std::wstring_view prefix) {
  std::lock_guard lock(mutex_);
  for (auto it = items_.begin(); it != items_.end();) {
    if (it->first.starts_with(prefix)) it = items_.erase(it);
    else ++it;
  }
}

void IconStore::clear() {
  std::lock_guard lock(mutex_);
  items_.clear();
}

bool IconStore::registerIcon(const std::wstring &key, HICON icon, int size) {
  if (key.empty() || !icon) return false;
  auto png = encodeIconPng(icon, size);
  if (png.empty()) return false;
  put(key, std::move(png));
  return true;
}

bool IconStore::registerResourceIcon(const std::wstring &key, HINSTANCE instance, UINT resourceId, int size) {
  auto icon = static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(resourceId), IMAGE_ICON, size, size, 0));
  if (!icon) return false;
  const bool ok = registerIcon(key, icon, size);
  DestroyIcon(icon);
  return ok;
}

bool IconStore::registerFileIcon(const std::wstring &key, const std::wstring &path, int size) {
  if (contains(key)) return true;
  auto img = quick::icons::read(quick::icons::Source::file(path), size);
  if (!img || !img->handle) img = quick::icons::read(quick::icons::Source::system(SIID_FOLDER), size);
  return img && img->handle ? registerIcon(key, img->handle, size) : false;
}

bool IconStore::registerLocationIcon(const std::wstring &key, const std::wstring &iconSpec,
                                     const std::wstring &fallbackPath, int size) {
  if (contains(key)) return true;
  HICON extracted = extractLocationIcon(iconSpec, size);
  if (extracted) {
    const bool ok = registerIcon(key, extracted, size);
    DestroyIcon(extracted);
    if (ok) return true;
  }
  if (!fallbackPath.empty()) {
    auto img = quick::icons::read(quick::icons::Source::file(fallbackPath), size);
    if (img && img->handle) return registerIcon(key, img->handle, size);
  }
  return false;
}

} // namespace settings_web
