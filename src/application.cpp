#include "blockyard/application.hpp"

#include <string>

namespace blockyard {

int Application::run(HINSTANCE instance, int showCommand) {
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.style = CS_HREDRAW | CS_VREDRAW;
    windowClass.lpfnWndProc = &Application::windowProcedure;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
    windowClass.lpszClassName = windowClassName;

    if (RegisterClassExW(&windowClass) == 0) {
        MessageBoxW(
            nullptr,
            L"Blockyard could not register its main window.",
            L"Blockyard",
            MB_OK | MB_ICONERROR
        );
        return 1;
    }

    window_ = CreateWindowExW(
        0,
        windowClassName,
        L"Blockyard",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        1100,
        720,
        nullptr,
        nullptr,
        instance,
        this
    );

    if (window_ == nullptr) {
        MessageBoxW(
            nullptr,
            L"Blockyard could not create its main window.",
            L"Blockyard",
            MB_OK | MB_ICONERROR
        );
        UnregisterClassW(windowClassName, instance);
        return 1;
    }

    ShowWindow(window_, showCommand);
    UpdateWindow(window_);

    MSG message{};
    BOOL result = 0;
    while ((result = GetMessageW(&message, nullptr, 0, 0)) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    UnregisterClassW(windowClassName, instance);

    if (result == -1) {
        return 1;
    }

    return static_cast<int>(message.wParam);
}

LRESULT CALLBACK Application::windowProcedure(
    HWND window,
    UINT message,
    WPARAM wParam,
    LPARAM lParam
) {
    Application* application = nullptr;

    if (message == WM_NCCREATE) {
        const auto* createStruct =
            reinterpret_cast<const CREATESTRUCTW*>(lParam);
        application = static_cast<Application*>(createStruct->lpCreateParams);

        if (application == nullptr) {
            return FALSE;
        }

        SetWindowLongPtrW(
            window,
            GWLP_USERDATA,
            reinterpret_cast<LONG_PTR>(application)
        );
        application->window_ = window;
    } else {
        application = reinterpret_cast<Application*>(
            GetWindowLongPtrW(window, GWLP_USERDATA)
        );
    }

    if (application != nullptr) {
        return application->handleMessage(window, message, wParam, lParam);
    }

    return DefWindowProcW(window, message, wParam, lParam);
}

LRESULT Application::handleMessage(
    HWND window,
    UINT message,
    WPARAM wParam,
    LPARAM lParam
) {
    switch (message) {
    case WM_PAINT: {
        PAINTSTRUCT paint{};
        HDC deviceContext = BeginPaint(window, &paint);

        RECT clientArea{};
        GetClientRect(window, &clientArea);

        const wchar_t* welcomeText =
            L"Blockyard Windows Client\n\nNative C++ foundation initialized. "
            L"Rendering, networking, and gameplay modules are next.";

        SetBkMode(deviceContext, TRANSPARENT);
        SetTextColor(deviceContext, GetSysColor(COLOR_WINDOWTEXT));

        RECT textArea = clientArea;
        InflateRect(&textArea, -32, -32);
        DrawTextW(
            deviceContext,
            welcomeText,
            -1,
            &textArea,
            DT_LEFT | DT_TOP | DT_WORDBREAK
        );

        EndPaint(window, &paint);
        return 0;
    }

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;

    default:
        return DefWindowProcW(window, message, wParam, lParam);
    }
}

} // namespace blockyard
