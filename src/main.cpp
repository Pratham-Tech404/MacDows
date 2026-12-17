#include "macdows/ipsw/ipsw_inspector.hpp"

#include <windows.h>
#include <shobjidl.h>

#include <algorithm>
#include <cstdint>
#include <cwchar>
#include <filesystem>
#include <iterator>
#include <string>
#include <vector>

namespace {

constexpr int kOpenImageButtonId = 1001;
constexpr int kStatusLabelId = 1002;
constexpr int kPathLabelId = 1003;
constexpr int kEntryListId = 1004;

HWND g_statusLabel = nullptr;
HWND g_pathLabel = nullptr;
HWND g_entryList = nullptr;

std::wstring Utf8ToWide(const std::string& value) {
    if (value.empty()) {
        return {};
    }

    int required = MultiByteToWideChar(
        CP_UTF8, MB_ERR_INVALID_CHARS, value.c_str(), -1, nullptr, 0
    );
    UINT codePage = CP_UTF8;

    if (required == 0) {
        codePage = CP_ACP;
        required = MultiByteToWideChar(
            codePage, 0, value.c_str(), -1, nullptr, 0
        );
    }

    if (required <= 1) {
        return L"(filename could not be decoded)";
    }

    std::wstring result(static_cast<std::size_t>(required), L'\0');
    MultiByteToWideChar(
        codePage, 0, value.c_str(), -1, result.data(), required
    );
    result.resize(static_cast<std::size_t>(required - 1));
    return result;
}

std::wstring FormatMiB(std::uint64_t bytes) {
    constexpr double kMiB = 1024.0 * 1024.0;
    return std::to_wstring(static_cast<double>(bytes) / kMiB).substr(0, 8) + L" MiB";
}

void SetStatus(const std::wstring& message) {
    if (g_statusLabel != nullptr) {
        SetWindowTextW(g_statusLabel, message.c_str());
    }
}

void PopulateEntryList(const macdows::ipsw::Inspection& inspection) {
    SendMessageW(g_entryList, LB_RESETCONTENT, 0, 0);

    std::vector<const macdows::ipsw::ArchiveEntry*> important;
    important.reserve(inspection.entries.size());

    for (const auto& entry : inspection.entries) {
        if (!entry.isDirectory &&
            entry.kind != macdows::ipsw::EntryKind::Other) {
            important.push_back(&entry);
        }
    }

    const bool showAll = important.empty();
    std::size_t shown = 0;

    for (const auto& entry : inspection.entries) {
        if (entry.isDirectory) {
            continue;
        }

        if (!showAll && entry.kind == macdows::ipsw::EntryKind::Other) {
            continue;
        }

        std::wstring line =
            L"[" + Utf8ToWide(macdows::ipsw::ToString(entry.kind)) + L"] " +
            Utf8ToWide(entry.path);

        if (entry.isEncrypted) {
            line += L"  [encrypted]";
        } else if (!entry.isSupported) {
            line += L"  [unsupported compression]";
        }

        SendMessageW(
            g_entryList,
            LB_ADDSTRING,
            0,
            reinterpret_cast<LPARAM>(line.c_str())
        );

        ++shown;
        if (shown >= 300) {
            break;
        }
    }

    if (shown == 0) {
        const wchar_t* emptyMessage =
            L"No file entries were found in this archive.";
        SendMessageW(
            g_entryList, LB_ADDSTRING, 0,
            reinterpret_cast<LPARAM>(emptyMessage)
        );
    } else if (inspection.entries.size() > shown) {
        const std::wstring note =
            L"...display limited to " + std::to_wstring(shown) + L" entries.";
        SendMessageW(
            g_entryList, LB_ADDSTRING, 0,
            reinterpret_cast<LPARAM>(note.c_str())
        );
    }
}

void InspectSelectedImage(const std::filesystem::path& path) {
    macdows::ipsw::Inspection inspection;
    std::string error;

    SetStatus(L"Reading ZIP central directory. Archive contents are not extracted.");
    SendMessageW(g_entryList, LB_RESETCONTENT, 0, 0);

    if (!macdows::ipsw::Inspect(path, inspection, error)) {
        SetStatus(L"Inspection failed: " + Utf8ToWide(error));
        return;
    }

    PopulateEntryList(inspection);

    std::wstring summary =
        L"Valid ZIP structure | " +
        std::to_wstring(inspection.entryCount) + L" entries | " +
        FormatMiB(inspection.totalUncompressedBytes) + L" uncompressed";

    if (inspection.isZip64) {
        summary += L" | ZIP64";
    }

    summary += inspection.hasBuildManifest
        ? L" | BuildManifest.plist found"
        : L" | BuildManifest.plist not found";

    summary += inspection.hasRestoreMetadata
        ? L" | Restore.plist found"
        : L" | Restore.plist not found";

    if (inspection.unsupportedEntryCount > 0) {
        summary += L" | " +
            std::to_wstring(inspection.unsupportedEntryCount) +
            L" encrypted/unsupported entries";
    }

    SetStatus(summary);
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

    const COMDLG_FILTERSPEC filters[] = {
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

                if (_wcsicmp(path.extension().c_str(), L".ipsw") != 0) {
                    SetStatus(L"Selected file does not have an .ipsw extension.");
                } else {
                    InspectSelectedImage(path);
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
            24, 20, 820, 28,
            window, nullptr, nullptr, nullptr
        );

        CreateWindowW(
            L"STATIC",
            L"Milestone 0.2 | Read-only IPSW archive inspection",
            WS_CHILD | WS_VISIBLE,
            24, 52, 820, 22,
            window, nullptr, nullptr, nullptr
        );

        CreateWindowW(
            L"BUTTON",
            L"Select IPSW",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
            24, 88, 150, 36,
            window,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(kOpenImageButtonId)),
            GetModuleHandleW(nullptr),
            nullptr
        );

        g_pathLabel = CreateWindowW(
            L"STATIC",
            L"No restore image selected.",
            WS_CHILD | WS_VISIBLE | SS_LEFT,
            24, 136, 850, 36,
            window,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(kPathLabelId)),
            GetModuleHandleW(nullptr),
            nullptr
        );

        g_statusLabel = CreateWindowW(
            L"STATIC",
            L"Ready. Select an IPSW to inspect its ZIP directory.",
            WS_CHILD | WS_VISIBLE | SS_LEFT,
            24, 178, 850, 58,
            window,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(kStatusLabelId)),
            GetModuleHandleW(nullptr),
            nullptr
        );

        g_entryList = CreateWindowExW(
            WS_EX_CLIENTEDGE,
            L"LISTBOX",
            nullptr,
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL |
                LBS_NOINTEGRALHEIGHT | LBS_DISABLENOSCROLL,
            24, 246, 850, 330,
            window,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(kEntryListId)),
            GetModuleHandleW(nullptr),
            nullptr
        );

        SendMessageW(g_entryList, LB_SETHORIZONTALEXTENT, 1400, 0);
        return 0;
    }

    case WM_COMMAND:
        if (LOWORD(wParam) == kOpenImageButtonId) {
            OpenIspw(window);
            return 0;
        }
        break;

    case WM_SIZE:
        if (g_entryList != nullptr) {
            const int width = LOWORD(lParam);
            const int height = HIWORD(lParam);
            MoveWindow(g_entryList, 24, 246,
                std::max(200, width - 48),
                std::max(100, height - 270), TRUE);
        }
        if (g_pathLabel != nullptr) {
            MoveWindow(g_pathLabel, 24, 136,
                std::max(200, LOWORD(lParam) - 48), 36, TRUE);
        }
        if (g_statusLabel != nullptr) {
            MoveWindow(g_statusLabel, 24, 178,
                std::max(200, LOWORD(lParam) - 48), 58, TRUE);
        }
        return 0;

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

    constexpr wchar_t kWindowClass[] = L"MacDowsMainWindow";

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
        940, 680,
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
