#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>

#include <format>
#include <string>
#include <vector>

#include "errors.h"
#include "format.h"
#include "resource.h"
#include "types.h"

#define IDT_MEDIA_TIMER 1

static HWND window = nullptr;
static HWND console = nullptr;

static std::vector<std::string> allActiveDrives;
static std::string currentDrive = "";
static int driveLtrIdx = -1;
static bool forceFat32 = false;
static bool force32KiB = false;

bool isDriveUsable(const std::string& driveLabel) {
    std::string fullPath =  "\\\\.\\" + driveLabel;
    HANDLE handle = CreateFileA(fullPath.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if(handle == INVALID_HANDLE_VALUE) return false;

    STORAGE_PROPERTY_QUERY query{};
    query.PropertyId = StorageDeviceProperty;
    query.QueryType = PropertyStandardQuery;

    STORAGE_DEVICE_DESCRIPTOR dev{};
    DWORD bytes;

    if(!DeviceIoControl(handle, IOCTL_STORAGE_QUERY_PROPERTY, &query, sizeof(query), &dev, sizeof(dev), &bytes, NULL)) {
        CloseHandle(handle);
        return false;
    }

    bool hasStorage = DeviceIoControl(handle, IOCTL_STORAGE_CHECK_VERIFY2, NULL, 0, NULL, 0, &bytes, NULL);

    CloseHandle(handle);

    STORAGE_BUS_TYPE busType = dev.BusType;
    bool allowedStorageType = busType == BusTypeSd || busType == BusTypeMmc || busType == BusTypeUsb || busType == BusTypeUnknown;

    return dev.RemovableMedia && hasStorage && allowedStorageType;
}

static void DisplayDriveSize(HWND hwnd) {
    std::string labelText = "";
    std::string fullPath = "\\\\.\\" + currentDrive;
    HANDLE handle = CreateFileA(fullPath.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if(handle == INVALID_HANDLE_VALUE) {
        SetDlgItemTextA(hwnd, IDC_DRIVE_SIZE, "Can't get SD size");
        return;
    }

    DISK_GEOMETRY_EX diskGeometryEx;
    double diskSize;
    DWORD bytesReturned = 0;
    if(!DeviceIoControl(handle, IOCTL_DISK_GET_DRIVE_GEOMETRY_EX, nullptr, 0, &diskGeometryEx, sizeof(diskGeometryEx), &bytesReturned, nullptr)) {
        SetDlgItemTextA(hwnd, IDC_DRIVE_SIZE, "Can't get SD size");
        CloseHandle(handle);
        return;
    }
    CloseHandle(handle);

    diskSize = ((u64)diskGeometryEx.DiskSize.QuadPart) / 1048576; // Get size in mebibytes

    // enable force fat32 button for sdxc cards, disable otherwise
    if (diskSize > 32768) {
        EnableWindow(GetDlgItem(hwnd, IDC_CHECKBOX_FORCEFAT32), TRUE);
    } else {
        EnableWindow(GetDlgItem(hwnd, IDC_CHECKBOX_FORCEFAT32), FALSE);
    }

    // May need to handle SDUC in future if GPT table support is to be added
    if (diskSize < 1024) {
        labelText = std::format("{:.2f} MiB SD", diskSize);
    } else if (diskSize < 1048576) {
        labelText = std::format("{:.2f} GiB {}", diskSize/1024, diskSize > 32768 ? "SDXC" : "SDHC");
    } else {
        labelText = std::format("{:.2f} TiB SDXC", diskSize/1048576);
    }

    SetDlgItemTextA(hwnd, IDC_DRIVE_SIZE, labelText.c_str());
}

static void retrieveAllActiveDrives(void) {
    DWORD mask = GetLogicalDrives();
    // this should never happen, because C: will always exist
    if (mask == 0)
        return;

    for (int i = 0; i < 26; ++i) {
        if (mask & (1 << i)) {
            std::string driveLabel;
            driveLabel.push_back('A' + i);
            driveLabel.push_back(':');
            if(isDriveUsable(driveLabel))
                allActiveDrives.push_back(driveLabel);
        }
    }
}

static void OpenConsoleWindow(void)
{
    AllocConsole();
    freopen("CONOUT$", "w", stdout);
    freopen("CONOUT$", "w", stderr);
    console = GetConsoleWindow();
}

static void CloseConsoleWindow(void)
{
    if (console != nullptr)
    {
        FreeConsole();
        PostMessage(console, WM_CLOSE, 0, 0);
    }
}

static void OnDriveListSelChange(HWND hwnd, HWND comboBox) {
    int idx = SendMessage(comboBox, CB_GETCURSEL, 0, 0);
    driveLtrIdx = idx == CB_ERR ? driveLtrIdx : idx;
    // enable Format button once a valid drive is selected
    if (driveLtrIdx >= 0) {
        EnableWindow(GetDlgItem(hwnd, IDC_BUTTON_START), TRUE);
        currentDrive = allActiveDrives.at(driveLtrIdx);
        DisplayDriveSize(hwnd);
    } else {
        EnableWindow(GetDlgItem(hwnd, IDC_BUTTON_START), FALSE);
        EnableWindow(GetDlgItem(hwnd, IDC_CHECKBOX_FORCEFAT32), FALSE);
        SetDlgItemTextA(hwnd, IDC_DRIVE_SIZE, "No drive selected");
    }
}

static void InitDriveListComboBox(HWND hwnd) {
    // Initialize drive list
    HWND comboBox = GetDlgItem(hwnd, IDC_DRIVELIST);
    retrieveAllActiveDrives();
    // disable drive list if there are no drives, otherwise enable it
    if (allActiveDrives.size() == 0) {
        EnableWindow(comboBox, FALSE);
    } else {
        EnableWindow(comboBox, TRUE);
        for(u32 i=0; i < allActiveDrives.size(); i++)
        {
            ComboBox_AddString(comboBox, (LONG_PTR)allActiveDrives.at(i).c_str());
        }
        if(currentDrive == "" || ComboBox_SelectString(comboBox, -1, (LONG_PTR)currentDrive.c_str()) == CB_ERR)
            SendMessage(comboBox, CB_SETCURSEL, 0, 0);
    }
    OnDriveListSelChange(hwnd, comboBox);
}

static inline void ClearDriveListComboBox(HWND hwnd) {
    HWND comboBox = GetDlgItem(hwnd, IDC_DRIVELIST);
    ComboBox_ResetContent(comboBox);
    allActiveDrives.clear();
    driveLtrIdx = -1;
}

static void RefreshDriveListComboBox(HWND hwnd) {
    ClearDriveListComboBox(hwnd);
    InitDriveListComboBox(hwnd);
}

static void OnFormatButtonClick(HWND hwnd) {
    if(driveLtrIdx < 0)
    {
        MessageBox(hwnd, "You must select a drive first!", "Error", MB_OK | MB_ICONERROR);
        return;
    }

    // stop polling device changes temporarily
    KillTimer(hwnd, IDT_MEDIA_TIMER);

    switch(MessageBox(hwnd, "This will ERASE ALL DATA on this drive! Press Yes to continue", "Warning", MB_YESNO | MB_ICONWARNING)) {
        case IDCANCEL:
        case IDNO:
            MessageBox(hwnd, "Format has been cancelled.", "Info", MB_OK | MB_ICONINFORMATION);
            // start polling for device changes again
            SetTimer(hwnd, IDT_MEDIA_TIMER, 1000, NULL);
            return;
    }

    ArgFlags flags = {};
    flags.forceFat32 = forceFat32 ? 1 : 0;
    flags.force32KiB = force32KiB ? 1 : 0;

    char label[4 * 11 + 1] = {}; // Worst case 4 bytes per char.
    GetDlgItemText(hwnd, IDC_EDIT_DRIVELABEL, label, 12);

    OpenConsoleWindow();

    int rc = formatSd(allActiveDrives.at(driveLtrIdx).c_str(), label, flags, 0);
    if (rc != 0)
    {
        std::string errormsg = "Format failed: Error code " + std::to_string(rc) + "\n";
        printf(errormsg.c_str());

        if (rc > 0 && rc <= ERR_UNK_EXCEPTION)
            errormsg += error_description[rc] + "\nSee the console for more details.";
        else
            errormsg += "Unknown error occurred.";

        MessageBox(hwnd, errormsg.c_str(), "Error", MB_OK | MB_ICONERROR);
    }
    else
        MessageBox(hwnd, "Format successful.", "Success", MB_OK | MB_ICONINFORMATION);

    CloseConsoleWindow();
    // start polling for device changes again
    SetTimer(hwnd, IDT_MEDIA_TIMER, 1000, NULL);
}

static INT_PTR CALLBACK DialogProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch(message) {
        case WM_INITDIALOG: {
            InitDriveListComboBox(hwnd);

            // Set label limit to 11 characters
            Edit_LimitText(GetDlgItem(hwnd, IDC_EDIT_DRIVELABEL), 11);

            // Initialize GUI icons
            SendMessage(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)LoadIcon(GetModuleHandle(NULL), MAKEINTRESOURCE(IDI_ICON)));
            SendMessage(hwnd, WM_SETICON, ICON_BIG, (LPARAM)LoadIcon(GetModuleHandle(NULL), MAKEINTRESOURCE(IDI_ICON)));

            // Set storage polling timer (triggers every second)
            SetTimer(hwnd, IDT_MEDIA_TIMER, 1000, NULL);

            return TRUE;
        }
        case WM_DEVICECHANGE: {
            RefreshDriveListComboBox(hwnd);
            break;
        }
        case WM_TIMER: {
            switch(wParam) {
                    case IDT_MEDIA_TIMER: {
                        if(allActiveDrives.size() == 0) {
                            RefreshDriveListComboBox(hwnd);
                        } else {
                            std::vector<std::string> currentDriveList = allActiveDrives;
                            allActiveDrives.clear();
                            retrieveAllActiveDrives();
                            if(currentDriveList != allActiveDrives){
                                RefreshDriveListComboBox(hwnd);
                            }
                        }
                        break;
                    }
                }
                break;
        }
        case WM_COMMAND: {
            if (HIWORD(wParam) == BN_CLICKED && LOWORD(wParam) == IDC_BUTTON_REFERSH_DRIVES) {
                currentDrive = "";
                RefreshDriveListComboBox(hwnd);
                break;
            }

            if (HIWORD(wParam) == BN_CLICKED && LOWORD(wParam) == IDC_BUTTON_START) {
                OnFormatButtonClick(hwnd);
                break;
            }

            if (HIWORD(wParam) == BN_CLICKED && LOWORD(wParam) == IDC_CHECKBOX_FORCEFAT32) {
                forceFat32 = SendMessage((HWND)lParam, BM_GETCHECK, 0, 0) == BST_CHECKED;
                // 32KiB cluster size requires FAT32; enable or disable it accordingly
                HWND cb32KiB = GetDlgItem(hwnd, IDC_CHECKBOX_FORCE32KIB);
                EnableWindow(cb32KiB, forceFat32 ? TRUE : FALSE);
                if (!forceFat32) {
                    // reset 32KiB when FAT32 is unchecked
                    Button_SetCheck(cb32KiB, BST_UNCHECKED);
                    force32KiB = false;
                }
                break;
            }

            if (HIWORD(wParam) == BN_CLICKED && LOWORD(wParam) == IDC_CHECKBOX_FORCE32KIB) {
                force32KiB = SendMessage((HWND)lParam, BM_GETCHECK, 0, 0) == BST_CHECKED;
                break;
            }

            if (HIWORD(wParam) == CBN_SELCHANGE && LOWORD(wParam) == IDC_DRIVELIST) {
                OnDriveListSelChange(hwnd, (HWND)lParam);
                break;
            }
            break;
        }
        case WM_NOTIFY: {
            switch (((LPNMHDR)lParam)->code) {
                case NM_CLICK:
                case NM_RETURN: {
                    PNMLINK pNMLink = (PNMLINK)lParam;
                    LITEM item = pNMLink->item;
                    ShellExecuteW(NULL, L"open", item.szUrl, NULL, NULL, SW_SHOW);
                    break;
                }
            }
            break;
        }
        case WM_CLOSE: {
            EndDialog(hwnd, LOWORD(wParam));
            break;
        }
        case WM_DESTROY: {
            KillTimer(hwnd, IDT_MEDIA_TIMER);
            break;
        }
    }
    return FALSE;
}

int guiMain(void) {
    FreeConsole();
    INITCOMMONCONTROLSEX controls{
        sizeof(INITCOMMONCONTROLSEX),
        ICC_LINK_CLASS,
    };
    InitCommonControlsEx(&controls);

    DialogBox(
        GetModuleHandle(NULL),    // Application instance
        "DIALOG_MAIN", // Dialog Resource ID
        window,                     // Parent window
        DialogProc              // Dialog Procedure
    );

    return 0;
}
