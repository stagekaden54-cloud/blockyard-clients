#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <Windows.h>

namespace blockyard {

class Application final {
public:
    Application() = default;
    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    [[nodiscard]] int run(HINSTANCE instance, int showCommand);

private:
    static constexpr wchar_t windowClassName[] = L"BlockyardNativeWindow";

    static LRESULT CALLBACK windowProcedure(
        HWND window,
        UINT message,
        WPARAM wParam,
        LPARAM lParam
    );

    [[nodiscard]] LRESULT handleMessage(
        HWND window,
        UINT message,
        WPARAM wParam,
        LPARAM lParam
    );

    HWND window_{nullptr};
};

} // namespace blockyard
