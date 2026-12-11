#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <wrl/client.h>
#include <chrono>
#include <thread>
#include "camera_capture.hpp"

namespace wsm::usb {
using Microsoft::WRL::ComPtr;
using namespace std::chrono_literals;

std::shared_ptr<CameraCapture> CameraCapture::start(std::wstring link, FrameSize size, Sink sink) {
    auto c = std::make_shared<CameraCapture>();
    c->link_ = std::move(link); c->size_ = size; c->sink_ = std::move(sink);
    std::thread([c] { c->run(); }).detach();
    return c;
}

// Colour bars with a moving line; or, for a camera Windows cannot open now, a plain dark picture,
// so the app in macOS shows a camera without a picture instead of waiting for ever.
void CameraCapture::pattern(unsigned tick, bool unavailable) {
    static constexpr uint8_t bars[8][3] = {{235, 128, 128}, {210, 16, 146}, {170, 166, 16}, {145, 54, 34},
                                           {106, 202, 222}, {81, 90, 240}, {41, 240, 110}, {16, 128, 128}};
    auto f = std::make_shared<std::vector<uint8_t>>(frame_bytes(size_));
    const unsigned line = tick * 8 % size_.width;
    uint8_t* p = f->data();
    for (unsigned y = 0; y < size_.height; ++y)
        for (unsigned x = 0; x < size_.width; x += 2, p += 4) {
            const uint8_t* b = bars[x * 8 / size_.width];
            const bool mark = !unavailable && x >= line && x < line + 8;
            p[0] = p[2] = unavailable ? 40 : mark ? 235 : b[0];
            p[1] = unavailable || mark ? 128 : b[1];
            p[3] = unavailable || mark ? 128 : b[2];
        }
    sink_(std::move(f));
}

bool CameraCapture::read_camera() {
    ComPtr<IMFAttributes> want, options;
    ComPtr<IMFMediaSource> source;
    ComPtr<IMFSourceReader> reader;
    ComPtr<IMFMediaType> type;
    HRESULT hr = MFCreateAttributes(&want, 2);
    if (SUCCEEDED(hr)) hr = want->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE, MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID);
    if (SUCCEEDED(hr)) hr = want->SetString(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_SYMBOLIC_LINK, link_.c_str());
    if (SUCCEEDED(hr)) hr = MFCreateDeviceSource(want.Get(), &source);
    if (SUCCEEDED(hr)) hr = MFCreateAttributes(&options, 2);
    if (SUCCEEDED(hr)) hr = options->SetUINT32(MF_SOURCE_READER_ENABLE_ADVANCED_VIDEO_PROCESSING, TRUE);
    if (SUCCEEDED(hr)) hr = MFCreateSourceReaderFromMediaSource(source.Get(), options.Get(), &reader);
    const DWORD video = DWORD(MF_SOURCE_READER_FIRST_VIDEO_STREAM);
    // The camera's own mode nearest the size asked for, at 24 frames a second or more: scaling a
    // 1080p mode down for a 480p picture would only cost time.
    ComPtr<IMFMediaType> best; uint64_t best_score = ~0ull;
    for (DWORD i = 0; SUCCEEDED(hr); ++i) {
        ComPtr<IMFMediaType> t;
        if (FAILED(reader->GetNativeMediaType(video, i, &t))) break;
        UINT32 w = 0, h = 0, num = 0, den = 1;
        MFGetAttributeSize(t.Get(), MF_MT_FRAME_SIZE, &w, &h);
        MFGetAttributeRatio(t.Get(), MF_MT_FRAME_RATE, &num, &den);
        const uint64_t score = uint64_t(std::abs(int(w) - size_.width) + std::abs(int(h) - size_.height)) * 4 +
            (w < size_.width ? 2000 : 0) + (den && num / den < 24 ? 20000 : 0);
        if (score < best_score) { best_score = score; best = t; }
    }
    if (SUCCEEDED(hr) && best) hr = reader->SetCurrentMediaType(video, nullptr, best.Get());
    if (SUCCEEDED(hr)) hr = MFCreateMediaType(&type);
    if (SUCCEEDED(hr)) hr = type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    if (SUCCEEDED(hr)) hr = type->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_YUY2);
    if (SUCCEEDED(hr)) hr = MFSetAttributeSize(type.Get(), MF_MT_FRAME_SIZE, size_.width, size_.height);
    if (SUCCEEDED(hr)) hr = MFSetAttributeRatio(type.Get(), MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
    if (SUCCEEDED(hr)) hr = reader->SetCurrentMediaType(video, nullptr, type.Get());
    log_line("camera open %ux%u hr=%08lx", size_.width, size_.height, hr);
    bool any = false;
    unsigned frames = 0; auto since = std::chrono::steady_clock::now();
    while (SUCCEEDED(hr) && !stopped_) {
        DWORD stream = 0, flags = 0; LONGLONG stamp = 0;
        ComPtr<IMFSample> sample; ComPtr<IMFMediaBuffer> buffer;
        hr = reader->ReadSample(video, 0, &stream, &flags, &stamp, &sample);
        if (FAILED(hr) || flags & (MF_SOURCE_READERF_ERROR | MF_SOURCE_READERF_ENDOFSTREAM)) break;
        if (!sample || FAILED(sample->ConvertToContiguousBuffer(&buffer))) continue;
        BYTE* data = nullptr; DWORD length = 0;
        if (FAILED(buffer->Lock(&data, nullptr, &length))) continue;
        if (length >= frame_bytes(size_)) {
            sink_(std::make_shared<std::vector<uint8_t>>(data, data + frame_bytes(size_)));
            any = true; ++frames;
        }
        buffer->Unlock();
        const auto now = std::chrono::steady_clock::now();
        if (now - since > 5s) { log_line("camera gives %.1f fps", frames / std::chrono::duration<double>(now - since).count()); frames = 0; since = now; }
    }
    if (source) source->Shutdown();
    log_line("camera closed hr=%08lx", hr);
    return any;
}

void CameraCapture::run() {
    const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    const bool mf = SUCCEEDED(MFStartup(MF_VERSION, MFSTARTUP_LITE));
    if (link_.empty()) {
        auto next = std::chrono::steady_clock::now();
        for (unsigned t = 0; !stopped_; ++t) { pattern(t, false); next += 33333us; std::this_thread::sleep_until(next); }
    }
    while (!stopped_) {
        if (mf) read_camera();
        // In use by a Windows app, switched off by its privacy switch, or unplugged: try again.
        for (int i = 0; i < 10 && !stopped_; ++i) { pattern(0, true); std::this_thread::sleep_for(200ms); }
    }
    if (mf) MFShutdown();
    if (com) CoUninitialize();
}
}  // namespace wsm::usb
