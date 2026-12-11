#include "screen_source.hpp"

#include <dwmapi.h>
#include <dxgi1_2.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <mutex>
#include <vector>

#pragma comment(lib, "windowsapp.lib")
#pragma comment(lib, "dwmapi.lib")

namespace wsm::compositor {
namespace cap = winrt::Windows::Graphics::Capture;
namespace dx = winrt::Windows::Graphics::DirectX;

struct ScreenSource::Impl {
    HWND hwnd = nullptr;
    winrt::com_ptr<ID3D11Device> device;
    winrt::com_ptr<ID3D11DeviceContext> context;
    dx::Direct3D11::IDirect3DDevice rt_device{nullptr};
    cap::GraphicsCaptureItem item{nullptr};
    cap::Direct3D11CaptureFramePool pool{nullptr};
    cap::GraphicsCaptureSession session{nullptr};
    winrt::event_token arrived{}, closed{};
    std::function<void()> on_picture;
    std::atomic<bool> live{false};

    mutable std::mutex mu;
    winrt::com_ptr<ID3D11Texture2D> picture;
    UINT width = 0, height = 0;
    uint64_t number = 0;                            // of `picture`
    int64_t picture_ms = 0;
    // Pictures of the last 0.17 s, for windows that must wait for macOS' window list. Fewer and
    // further apart on a large screen: 250 MB of graphics memory at most, 80 MB at 1920x1080.
    struct Past { winrt::com_ptr<ID3D11Texture2D> texture; uint64_t number = 0; int64_t ms = 0; };
    std::vector<Past> past;
    size_t past_at = 0;
    int64_t past_ms = 0;
    static int64_t now_ms() {
        return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }
    winrt::Windows::Graphics::SizeInt32 pool_size{};

    void take() {
        // Only the newest one counts.
        cap::Direct3D11CaptureFrame frame{nullptr};
        while (auto next = pool.TryGetNextFrame()) frame = next;
        if (!frame) return;
        const int64_t ms = now_ms();
        winrt::com_ptr<ID3D11Texture2D> shot;
        const auto access = frame.Surface().as<::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
        if (FAILED(access->GetInterface(winrt::guid_of<ID3D11Texture2D>(), shot.put_void()))) return;
        const auto size = frame.ContentSize();
        // The picture has the window's frame around it, as DWM draws it.
        RECT outer{}, client{};
        POINT origin{};
        if (FAILED(DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &outer, sizeof outer)) ||
            !GetClientRect(hwnd, &client) || !ClientToScreen(hwnd, &origin)) return;
        D3D11_TEXTURE2D_DESC d{};
        shot->GetDesc(&d);
        const UINT left = static_cast<UINT>(std::max(0L, origin.x - outer.left)), top = static_cast<UINT>(std::max(0L, origin.y - outer.top));
        const UINT limit_w = std::min(d.Width, static_cast<UINT>(std::max(0, size.Width)));
        const UINT limit_h = std::min(d.Height, static_cast<UINT>(std::max(0, size.Height)));
        if (left < limit_w && top < limit_h && client.right > 0 && client.bottom > 0) {
            const UINT w = std::min(static_cast<UINT>(client.right), limit_w - left), h = std::min(static_cast<UINT>(client.bottom), limit_h - top);
            std::lock_guard<std::mutex> lk(mu);
            if (!picture || w != width || h != height) {
                D3D11_TEXTURE2D_DESC p{};
                p.Width = w; p.Height = h; p.MipLevels = p.ArraySize = 1;
                p.Format = DXGI_FORMAT_B8G8R8A8_UNORM; p.SampleDesc.Count = 1; p.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                picture = nullptr;
                past.clear();
                if (FAILED(device->CreateTexture2D(&p, nullptr, picture.put()))) return;
                width = w; height = h;
                past.resize(std::clamp<size_t>(250'000'000u / (static_cast<size_t>(w) * h * 4), 3, 10));
                past_at = 0;
                for (auto& o : past)
                    if (FAILED(device->CreateTexture2D(&p, nullptr, o.texture.put()))) { past.clear(); break; }
            }
            // The one before this goes into the past, unless the last one there is too recent.
            if (!past.empty() && number && ms - past_ms >= 170 / static_cast<int64_t>(past.size()) - 5) {
                auto& o = past[past_at];
                past_at = (past_at + 1) % past.size();
                context->CopyResource(o.texture.get(), picture.get());
                o.number = number; o.ms = picture_ms;
                past_ms = ms;
            }
            const D3D11_BOX box{left, top, 0, left + w, top + h, 1};
            context->CopySubresourceRegion(picture.get(), 0, 0, 0, 0, shot.get(), 0, &box);
            ++number;
            picture_ms = ms;
        }
        if (size.Width != pool_size.Width || size.Height != pool_size.Height) {
            pool_size = size;
            frame = nullptr;
            if (size.Width > 0 && size.Height > 0) pool.Recreate(rt_device, dx::DirectXPixelFormat::B8G8R8A8UIntNormalized, 3, size);
        }
    }
};

ScreenSource::ScreenSource() = default;
ScreenSource::~ScreenSource() { stop(); }

bool ScreenSource::start(ID3D11Device* device, HWND window, std::function<void()> on_picture, std::string& err) {
    stop();
    try {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
    } catch (const winrt::hresult_error&) {}        // this thread has one already
    try {
        auto p = std::make_shared<Impl>();
        p->hwnd = window;
        p->on_picture = std::move(on_picture);
        p->device.copy_from(device);
        device->GetImmediateContext(p->context.put());
        winrt::com_ptr<IDXGIDevice> dxgi;
        winrt::check_hresult(device->QueryInterface(dxgi.put()));
        winrt::com_ptr<::IInspectable> inspectable;
        winrt::check_hresult(CreateDirect3D11DeviceFromDXGIDevice(dxgi.get(), inspectable.put()));
        p->rt_device = inspectable.as<dx::Direct3D11::IDirect3DDevice>();
        const auto interop = winrt::get_activation_factory<cap::GraphicsCaptureItem, IGraphicsCaptureItemInterop>();
        winrt::check_hresult(interop->CreateForWindow(window, winrt::guid_of<cap::GraphicsCaptureItem>(), winrt::put_abi(p->item)));
        p->pool_size = p->item.Size();
        p->pool = cap::Direct3D11CaptureFramePool::CreateFreeThreaded(p->rt_device, dx::DirectXPixelFormat::B8G8R8A8UIntNormalized, 3, p->pool_size);
        p->session = p->pool.CreateCaptureSession(p->item);
        p->session.IsCursorCaptureEnabled(false);
        p->session.IsBorderRequired(false);
        // Weak: a picture on its way while this stops must not keep or use what is gone.
        p->arrived = p->pool.FrameArrived([weak = std::weak_ptr<Impl>(p)](auto&&, auto&&) {
            const auto self = weak.lock();
            if (!self || !self->live) return;
            try { self->take(); } catch (const winrt::hresult_error&) { self->live = false; return; }
            if (self->on_picture) self->on_picture();
        });
        p->closed = p->item.Closed([weak = std::weak_ptr<Impl>(p)](auto&&, auto&&) { if (const auto self = weak.lock()) self->live = false; });
        p->live = true;
        p->session.StartCapture();
        impl_ = std::move(p);
        return true;
    } catch (const winrt::hresult_error& e) {
        err = winrt::to_string(e.message());
        return false;
    }
}

void ScreenSource::stop() {
    if (!impl_) return;
    const auto p = std::move(impl_);
    impl_.reset();
    p->live = false;
    try {
        p->pool.FrameArrived(p->arrived);
        p->item.Closed(p->closed);
        p->session.Close();
        p->pool.Close();
    } catch (const winrt::hresult_error&) {}
}

HWND ScreenSource::window() const { return impl_ && impl_->live && IsWindow(impl_->hwnd) ? impl_->hwnd : nullptr; }

bool ScreenSource::with_picture(const std::function<void(ID3D11Texture2D*, UINT, UINT, const Which&)>& use, int64_t until) const {
    const auto p = impl_;
    if (!p || !p->live) return false;
    std::lock_guard<std::mutex> lk(p->mu);
    if (!p->picture) return false;
    if (p->picture_ms <= until) { use(p->picture.get(), p->width, p->height, {p->number, true}); return true; }
    const Impl::Past* best = nullptr;
    for (const auto& o : p->past) if (o.number && o.ms <= until && (!best || o.number > best->number)) best = &o;
    if (!best) return false;
    use(best->texture.get(), p->width, p->height, {best->number, false});
    return true;
}

int64_t ScreenSource::next_picture_ms(int64_t after) const {
    const auto p = impl_;
    if (!p) return INT64_MAX;
    std::lock_guard<std::mutex> lk(p->mu);
    int64_t next = p->number && p->picture_ms > after ? p->picture_ms : INT64_MAX;
    for (const auto& o : p->past) if (o.number && o.ms > after) next = std::min(next, o.ms);
    return next;
}

}  // namespace wsm::compositor
