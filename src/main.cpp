#include <windows.h>
#include <shobjidl.h>

#include <array>
#include <filesystem>
#include <fstream>
#include <string>

namespace {
constexpr int kOpenImageButtonId = 1001;
constexpr int kStatusLabelId = 1002;
constexpr int kPathLabelId = 1003;

HWND g_statusLabel = nullptr;
HWND g_pathLabel = nullptr;

bool HasZipSignature(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return false;
    }

    std::array<unsigned char, 4> signature{};
    file.read(reinterpret_cast<char*>(signature.data()),
              static_cast<std::streamsize>(signature.size()));

    if (file.gcount() < 4) {
        return false;
    }

    // Common ZIP signatures: local file header, empty archive, data descriptor.
    return signature == std::array<unsigned char, 4>{'P', 'K', 0x03, 0x04} ||
           signature == std::array<unsigned char, 4>{'P', 'K', 0x05, 0x06} ||
           signature == std::array<unsigned char, 4>{'P', 'K', 0x07, 0x08};
}

std::wstring FormatFileSize(std::uintmax_t bytes) {
    constexpr double kMiB = 1024.0 * 1024.0;
    const double mib = static_cast<double>(bytes) / kMiB;
    return std::to_wstring(mib).substr(0, 6) + L" MiB";
}

void SetStatus(const std::wstring& message) {
    if (g_statusLabel) {
        SetWindowTextW(g_statusLabel, message.c_str());
    }
}

void OpenIspw(HWND owner) {
    IFileOpenDialog* dialog = nullptr;
    HRESULT result = CoCreateInstance(
        CLSID_FileOpenDialog,
        nullptr,
        CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&dialog)
    );

    if (FAILED(result) || dialog == nullptr) {
        SetStatus(L"Could not open the Windows file picker.");
        return;
    }

    COMDLG_FILTERSPEC filters[] = {
        {L"Apple restore images (*.ipsw)", L"*.ipsw"},
        {L"All files (*.*)", L"*.*"}
    };

    DWORD options = 0;
    dialog->GetOptions(&options);
    dialog->SetOptions(options | FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST);
    dialog->SetFileTypes(static_cast<UINT>(std::size(filters)), filters);
    dialog->SetTitle(L"Select an Apple restore image");

    result = dialog->Show(owner);
    if (SUCCEEDED(result)) {
        IShellItem* item = nullptr;
        result = dialog->GetResult(&item);

        if (SUCCEEDED(result) && item != nullptr) {
            PWSTR rawPath = nullptr;
            result = item->GetDisplayName(SIGDN_FILESYSPATH, &rawPath);

            if (SUCCEEDED(result) && rawPath != nullptr) {
                const std::filesystem::path path(rawPath);
                CoTaskMemFree(rawPath);

                SetWindowTextW(g_pathLabel, path.c_str());

                try {
                    const auto fileSize = std::filesystem::file_size(path);
                    const bool hasZipSignature = HasZipSignature(path);
                    const auto extension = path.extension().wstring();

                    if (_wcsicmp(extension.c_str(), L".ipsw") != 0) {
                        SetStatus(L"Selected file is not named with the .ipsw extension.");
                    } else if (!hasZipSignature) {
                        SetStatus(L"File selected, but the expected ZIP signature was not found.");
                    } else {
                        SetStatus(
                            L"IPSW container signature detected. " +
                            FormatFileSize(fileSize) +
                            L". Full archive inspection is not implemented yet."
                        );
                    }
                } catch (const std::filesystem::filesystem_error&) {
                    SetStatus(L"Could not read file metadata.");
                }
            } else {
                SetStatus(L"Could not retrieve the selected file path.");
            }

            item->Release();
        }
    } else if (result != HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
        SetStatus(L"File selection failed.");
    }

    dialog->Release();
}

LRESULT CALLBACK WindowProcedure(
    HWND window,
    UINT message,
    WPARAM wParam,
    LPARAM lParam
) {
    switch (message) {
    case WM_CREATE: {
        CreateWindowW(
            L"STATIC",
            L"Apple Silicon macOS compatibility research for Windows",
            WS_CHILD | WS_VISIBLE,
            28, 24, 620, 28,
            window, nullptr, nullptr, nullptr
        );

        CreateWindowW(
            L"STATIC",
            L"Milestone 0.1 | Native Windows shell",
            WS_CHILD | WS_VISIBLE,
            28, 58, 620, 22,
            window, nullptr, nullptr, nullptr
        );

        CreateWindowW(
            L"BUTTON",
            L"Select IPSW",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
            28, 104, 150, 36,
            window,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(kOpenImageButtonId)),
            GetModuleHandleW(nullptr),
            nullptr
        );

        g_pathLabel = CreateWindowW(
            L"STATIC",
            L"No restore image selected.",
            WS_CHILD | WS_VISIBLE | SS_LEFT,
            28, 158, 650, 42,
            window,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(kPathLabelId)),
            GetModuleHandleW(nullptr),
            nullptr
        );

        g_statusLabel = CreateWindowW(
            L"STATIC",
            L"Ready. Select an IPSW to begin basic file checks.",
            WS_CHILD | WS_VISIBLE | SS_LEFT,
            28, 218, 650, 54,
            window,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(kStatusLabelId)),
            GetModuleHandleW(nullptr),
            nullptr
        );
        return 0;
    }

    case WM_COMMAND:
        if (LOWORD(wParam) == kOpenImageButtonId) {
            OpenIspw(window);
            return 0;
        }
        break;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(window, message, wParam, lParam);
}
} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand) {
    const HRESULT comResult = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool uninitializeCom = SUCCEEDED(comResult);

    const wchar_t kWindowClass[] = L"MacDowsMainWindow";

    WNDCLASSW windowClass{};
    windowClass.lpfnWndProc = WindowProcedure;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    windowClass.lpszClassName = kWindowClass;

    if (!RegisterClassW(&windowClass)) {
        if (uninitializeCom) {
            CoUninitialize();
        }
        return 1;
    }

    HWND window = CreateWindowExW(
        0,
        kWindowClass,
        L"MacDows",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT,
        740, 360,
        nullptr,
        nullptr,
        instance,
        nullptr
    );

    if (window == nullptr) {
        if (uninitializeCom) {
            CoUninitialize();
        }
        return 1;
    }

    ShowWindow(window, showCommand);
    UpdateWindow(window);

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    if (uninitializeCom) {
        CoUninitialize();
    }

    return static_cast<int>(message.wParam);
}
