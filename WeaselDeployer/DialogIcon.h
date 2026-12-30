#pragma once

#include "resource.h"
#include <windows.h>

inline void SetDeployerDialogIcon(HWND hwnd) {
  const auto load_icon = [](int cx, int cy) {
    return reinterpret_cast<HICON>(LoadImageW(
        GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_DEPLOY), IMAGE_ICON, cx,
        cy, LR_SHARED));
  };
  if (HICON big_icon =
          load_icon(GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON)))
    SendMessageW(hwnd, WM_SETICON, ICON_BIG,
                 reinterpret_cast<LPARAM>(big_icon));
  if (HICON small_icon = load_icon(GetSystemMetrics(SM_CXSMICON),
                                   GetSystemMetrics(SM_CYSMICON)))
    SendMessageW(hwnd, WM_SETICON, ICON_SMALL,
                 reinterpret_cast<LPARAM>(small_icon));
}
