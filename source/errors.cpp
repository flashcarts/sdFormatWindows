#include <windows.h>
#include <cstdio>
#include "errors.h"

// display the windows error in the console
void displayWindowsError(DWORD error_code) {
    static char error_buffer[65535];
    error_buffer[0] = '\0';
    FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, error_code,
                   MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
                   error_buffer, static_cast<DWORD>(sizeof(error_buffer)), nullptr);
    printf("Error description: %s", error_buffer);
}
