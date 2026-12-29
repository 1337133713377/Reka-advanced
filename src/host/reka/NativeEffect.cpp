#include "NativeEffect.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace c1202
{
namespace
{
constexpr wchar_t kWindowClass[] = L"RekaAdvancedPluginWindow";
constexpr UINT_PTR kIdleTimer = 1;

RECT frameFor (HWND window, int width, int height)
{
    RECT frame { 0, 0, width, height };
    AdjustWindowRectExForDpi (&frame, (DWORD) GetWindowLongPtrW (window, GWL_STYLE), FALSE, (DWORD) GetWindowLongPtrW (window, GWL_EXSTYLE), GetDpiForWindow (window));
    return frame;
}
} // namespace

std::shared_ptr<NativeEffect> NativeEffect::load (const native::PluginDesc& desc, const std::vector<std::uint8_t>& state, Encoder encoder, std::string& error)
{
    auto plugin = native::loadPlugin (desc, error);
    if (plugin == nullptr)
        return nullptr;
    if (! plugin->hasEditor()) // JUCE lui fait une fenêtre avec la liste de ses paramètres
    {
        error = "pas d'interface";
        return nullptr;
    }
    if (! state.empty() && ! plugin->setState (state))
    {
        error = "réglages refusés";
        return nullptr;
    }
    return std::shared_ptr<NativeEffect> (new NativeEffect (std::move (plugin), desc.name, std::move (encoder)));
}

NativeEffect::NativeEffect (std::unique_ptr<native::Plugin> p, std::string name, Encoder encoder)
    : plugin (std::move (p)), displayName (std::move (name)), encode (std::move (encoder))
{
    plugin->hooks.resizeEditor = [this] (int width, int height) { fitWindow (width, height); };
    plugin->hooks.latencyChanged = [this]
    {
        if (GetCurrentThreadId() == thread)
            refreshLatency();
        else
            latencyAsked.store (true);
    };
    refreshLatency();
}

NativeEffect::~NativeEffect()
{
    closeWindow();
    plugin->hooks = {};
}

void NativeEffect::prepare (double sampleRate, int maxBlockSize)
{
    // Déjà prêt : on n'y touche pas, comme REKA. Le redémarrer couperait son son.
    if (! (plugin->isPrepared() && plugin->preparedRate() == sampleRate && plugin->preparedBlock() == maxBlockSize))
        plugin->prepare (sampleRate, maxBlockSize);
    refreshLatency();
}

void NativeEffect::process (float* const* stereo, int numSamples) noexcept
{
    skipped = true;
    if (! plugin->isPrepared() || numSamples > plugin->preparedBlock())
        return;
    try
    {
        plugin->process (stereo, stereo, numSamples);
    }
    catch (...)
    {
        return; // une exception C++ ne doit pas remonter jusqu'au pilote audio
    }
    skipped = false;
}

std::string NativeEffect::saveState()
{
    changed = false;
    std::vector<std::uint8_t> state;
    if (plugin->getState (state))
        saved = encode (state, std::atoi (plugin->desc().uid.c_str()));
    return saved;
}

bool NativeEffect::openWindow (HWND inFrontOf, const std::string& title, std::function<void()> onClosed)
{
    if (window != nullptr || ! plugin->hasEditor())
        return false;

    const auto module = GetModuleHandleW (nullptr);
    static const auto registered = [module]
    {
        WNDCLASSW c {};
        c.lpfnWndProc   = &NativeEffect::windowProc;
        c.hInstance     = module;
        c.hCursor       = LoadCursor (nullptr, IDC_ARROW);
        c.hbrBackground = (HBRUSH) GetStockObject (BLACK_BRUSH);
        c.lpszClassName = kWindowClass;
        return RegisterClassW (&c);
    }();
    if (registered == 0)
        return false;

    // Sa taille n'est connue qu'une fois le plugin installé dedans : elle ne se montre qu'après.
    window = CreateWindowExW (0, kWindowClass, native::widen (title).c_str(), WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
                              CW_USEDEFAULT, CW_USEDEFAULT, 640, 400, inFrontOf, nullptr, module, nullptr);
    if (window == nullptr)
        return false;
    SetWindowLongPtrW (window, GWLP_USERDATA, (LONG_PTR) this);
    changed = true;
    int width = 640, height = 400;
    if (! plugin->openEditor (window, width, height))
    {
        closeWindow();
        return false;
    }
    if (plugin->canResizeEditor())
        SetWindowLongPtrW (window, GWL_STYLE, GetWindowLongPtrW (window, GWL_STYLE) | WS_THICKFRAME | WS_MAXIMIZEBOX);
    fitWindow (width, height);

    // Au milieu de la console, sans déborder de l'écran.
    RECT mine {}, over {};
    GetWindowRect (window, &mine);
    MONITORINFO screen {};
    screen.cbSize = sizeof (screen);
    GetMonitorInfoW (MonitorFromWindow (inFrontOf != nullptr ? inFrontOf : window, MONITOR_DEFAULTTONEAREST), &screen);
    if (inFrontOf == nullptr || IsIconic (inFrontOf) || ! GetWindowRect (inFrontOf, &over))
        over = screen.rcWork;
    const int w = (int) (mine.right - mine.left), h = (int) (mine.bottom - mine.top);
    const int x = std::max ((int) screen.rcWork.left, std::min ((int) (over.left + over.right - w) / 2, (int) screen.rcWork.right - w));
    const int y = std::max ((int) screen.rcWork.top, std::min ((int) (over.top + over.bottom - h) / 2, (int) screen.rcWork.bottom - h));
    SetWindowPos (window, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);

    whenClosed = std::move (onClosed);
    SetTimer (window, kIdleTimer, 30, nullptr);
    ShowWindow (window, SW_SHOWNORMAL);
    SetForegroundWindow (window);
    return true;
}

void NativeEffect::closeWindow()
{
    whenClosed = nullptr;
    if (window == nullptr)
        return;
    const auto closing = std::exchange (window, nullptr);
    plugin->closeEditor();
    SetWindowLongPtrW (closing, GWLP_USERDATA, 0);
    DestroyWindow (closing);
}

void NativeEffect::bringToFront()
{
    if (window == nullptr)
        return;
    if (IsIconic (window))
        ShowWindow (window, SW_RESTORE);
    SetForegroundWindow (window);
}

void NativeEffect::setTitle (const std::string& title)
{
    if (window != nullptr)
        SetWindowTextW (window, native::widen (title).c_str());
}

void NativeEffect::fitWindow (int width, int height)
{
    if (window == nullptr || width <= 0 || height <= 0)
        return;
    const auto before = std::exchange (fitting, true);
    const auto frame = frameFor (window, width, height);
    SetWindowPos (window, nullptr, 0, 0, frame.right - frame.left, frame.bottom - frame.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    fitting = before;
}

LRESULT CALLBACK NativeEffect::windowProc (HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    auto* self = (NativeEffect*) GetWindowLongPtrW (window, GWLP_USERDATA);
    return self != nullptr && self->window == window ? self->message (message, wparam, lparam) : DefWindowProcW (window, message, wparam, lparam);
}

LRESULT NativeEffect::message (UINT message, WPARAM wparam, LPARAM lparam)
{
    const auto self = window;
    switch (message)
    {
        case WM_CLOSE:
        {
            const auto told = std::exchange (whenClosed, nullptr);
            closeWindow();
            if (told != nullptr)
                told(); // peut détruire cet objet : ne rien faire ensuite
            return 0;
        }
        case WM_DESTROY: // Windows la ferme avec la console, sans passer par nous
        {
            const auto told = std::exchange (whenClosed, nullptr);
            window = nullptr;
            SetWindowLongPtrW (self, GWLP_USERDATA, 0);
            plugin->closeEditor();
            if (told != nullptr)
                told();
            return 0;
        }
        case WM_TIMER:
            plugin->editorIdle();
            if (latencyAsked.exchange (false))
                refreshLatency();
            return 0;
        case WM_SIZING:
        {
            auto& wanted = *reinterpret_cast<RECT*> (lparam);
            const auto frame = frameFor (self, 0, 0);
            const int extraWidth = frame.right - frame.left, extraHeight = frame.bottom - frame.top;
            int width = std::max (1, (int) (wanted.right - wanted.left) - extraWidth), height = std::max (1, (int) (wanted.bottom - wanted.top) - extraHeight);
            plugin->constrainEditor (width, height);
            if (wparam == WMSZ_LEFT || wparam == WMSZ_TOPLEFT || wparam == WMSZ_BOTTOMLEFT)
                wanted.left = wanted.right - width - extraWidth;
            else
                wanted.right = wanted.left + width + extraWidth;
            if (wparam == WMSZ_TOP || wparam == WMSZ_TOPLEFT || wparam == WMSZ_TOPRIGHT)
                wanted.top = wanted.bottom - height - extraHeight;
            else
                wanted.bottom = wanted.top + height + extraHeight;
            return TRUE;
        }
        case WM_SIZE:
            if (! fitting && wparam != SIZE_MINIMIZED && plugin->canResizeEditor())
                plugin->editorResized (LOWORD (lparam), HIWORD (lparam));
            return 0;
        default:
            return DefWindowProcW (self, message, wparam, lparam);
    }
}
} // namespace c1202
