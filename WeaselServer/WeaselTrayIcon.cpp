#include "stdafx.h"
#include "WeaselTrayIcon.h"
#include <atlstr.h>

// nasty
#include <resource.h>

static UINT mode_icon[] = {IDI_ZH, IDI_ZH, IDI_EN, IDI_CAPS, IDI_RELOAD};
static const WCHAR* mode_label[] = {NULL, /*L"中文"*/ NULL, /*L"西文"*/ NULL,
                                    NULL, /*L"大写"*/ L"Under maintenance"};

LRESULT CALLBACK WeaselTrayIcon::StatusWndProc(HWND hwnd,
                                              UINT msg,
                                              WPARAM wParam,
                                              LPARAM lParam) {
  WeaselTrayIcon* self = reinterpret_cast<WeaselTrayIcon*>(
      GetWindowLongPtr(hwnd, GWLP_USERDATA));
  switch (msg) {
    case WM_NCCREATE: {
      CREATESTRUCT* cs = reinterpret_cast<CREATESTRUCT*>(lParam);
      SetWindowLongPtr(hwnd, GWLP_USERDATA,
                       reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
      return DefWindowProc(hwnd, msg, wParam, lParam);
    }
    case WM_PAINT: {
      PAINTSTRUCT ps;
      HDC hdc = BeginPaint(hwnd, &ps);
      RECT rc;
      GetClientRect(hwnd, &rc);
      HBRUSH background = CreateSolidBrush(RGB(240, 247, 241));
      FillRect(hdc, &rc, background);
      DeleteObject(background);
      const int icon_size = GetSystemMetrics(SM_CXSMICON);
      HICON icon = (HICON)LoadImageW(GetModuleHandle(NULL),
                                     MAKEINTRESOURCEW(IDI_ZH), IMAGE_ICON,
                                     icon_size, icon_size, LR_SHARED);
      DrawIconEx(hdc, 4, (rc.bottom - icon_size) / 2, icon, icon_size,
                 icon_size, 0, NULL, DI_NORMAL);
      HFONT font = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_TT_PRECIS,
                               CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                               DEFAULT_PITCH, L"Microsoft YaHei");
      HFONT old_font = (HFONT)SelectObject(hdc, font);
      SetBkMode(hdc, TRANSPARENT);
      SetTextColor(hdc, RGB(23, 49, 31));
      RECT text_rect = {4 + icon_size + 4, 0, rc.right - 2, rc.bottom};
      if (self)
        DrawTextW(hdc, &self->m_status_label, 1, &text_rect,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE);
      SelectObject(hdc, old_font);
      DeleteObject(font);
      EndPaint(hwnd, &ps);
      return 0;
    }
    case WM_LBUTTONUP:
    case WM_RBUTTONUP: {
      if (!self)
        return 0;
      POINT pt;
      GetCursorPos(&pt);
      HMENU menu = LoadMenuW(GetModuleHandle(NULL),
                             MAKEINTRESOURCE(IDR_MENU_POPUP));
      if (!menu)
        return 0;
      HMENU popup = GetSubMenu(menu, 0);
      UINT id = TrackPopupMenuEx(popup, TPM_RETURNCMD | TPM_NONOTIFY, pt.x,
                                 pt.y, hwnd, NULL);
      if (id && self->GetTargetWnd())
        PostMessage(self->GetTargetWnd(), WM_COMMAND, id, 0);
      DestroyMenu(menu);
      return 0;
    }
  }
  return DefWindowProc(hwnd, msg, wParam, lParam);
}

void WeaselTrayIcon::CreateStatusWindow() {
  HINSTANCE instance = GetModuleHandle(NULL);
  WNDCLASSEX wc = {0};
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = StatusWndProc;
  wc.hInstance = instance;
  wc.hCursor = LoadCursor(NULL, IDC_ARROW);
  wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
  wc.lpszClassName = L"WeaselStatusWindowClass";
  static bool registered = false;
  if (!registered && RegisterClassEx(&wc))
    registered = true;
  if (!registered)
    return;
  m_status_wnd = CreateWindowExW(
      WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
      L"WeaselStatusWindowClass", L"Moonkit", WS_POPUP, 0, 0, 56, 26, NULL,
      NULL, instance, this);
  if (m_status_wnd)
    ShowWindow(m_status_wnd, SW_SHOWNOACTIVATE);
}

void WeaselTrayIcon::UpdateStatusWindow(const WeaselTrayIconState& state) {
  const bool caps_locked = (GetAsyncKeyState(VK_CAPITAL) & 0x0001) != 0;
  m_status_label = state.ascii_mode ? (caps_locked ? L'A' : L'英') : L'中';
  if (!m_status_wnd)
    return;
  HWND tray = FindWindowW(L"Shell_TrayWnd", NULL);
  RECT tray_rect = {0};
  if (tray && GetWindowRect(tray, &tray_rect)) {
    SetWindowPos(m_status_wnd, HWND_TOPMOST, tray_rect.right - 64,
                 tray_rect.top - 30, 56, 26,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
  }
  InvalidateRect(m_status_wnd, NULL, TRUE);
}

void WeaselTrayIcon::DestroyStatusWindow() {
  if (m_status_wnd) {
    DestroyWindow(m_status_wnd);
    m_status_wnd = NULL;
  }
}

WeaselTrayIcon::WeaselTrayIcon(weasel::UI& ui)
    : m_style(ui.style()),
      m_status(ui.status()),
      m_mode(INITIAL),
      m_schema_zhung_icon(),
      m_schema_ascii_icon(),
      m_disabled(false),
      m_status_wnd(NULL),
      m_status_label(L'中') {}

void WeaselTrayIcon::CustomizeMenu(HMENU hMenu) {}

BOOL WeaselTrayIcon::Create(HWND hTargetWnd) {
  HMODULE hModule = GetModuleHandle(NULL);
  CIcon icon;
  icon.LoadIconW(IDI_ZH);
  BOOL bRet =
      CSystemTray::Create(hModule, NULL, WM_WEASEL_TRAY_NOTIFY,
                          get_weasel_ime_name().c_str(), icon, IDR_MENU_POPUP);
  if (hTargetWnd) {
    SetTargetWnd(hTargetWnd);
  }
  CreateStatusWindow();
  if (!m_style.display_tray_icon) {
    RemoveIcon();
  } else {
    AddIcon();
  }
  return bRet;
}

void WeaselTrayIcon::RequestRefresh() {
  std::lock_guard<std::mutex> lock(m_state_mutex);
  if (!m_refresh_enabled) {
    return;
  }
  m_pending_state = WeaselTrayIconState::From(m_style, m_status);
  if (m_refresh_pending) {
    return;
  }
  m_refresh_pending = true;
  if (!::PostMessage(GetTargetWnd(), WM_WEASEL_SERVICE_NOTIFY, 0, 0)) {
    m_refresh_pending = false;
  }
}

void WeaselTrayIcon::ApplyRefresh() {
  WeaselTrayIconState state;
  {
    std::lock_guard<std::mutex> lock(m_state_mutex);
    if (!m_refresh_pending || !m_refresh_enabled) {
      return;
    }
    state = m_pending_state;
    m_refresh_pending = false;
    m_refresh_in_progress = true;
  }
  Refresh(state);
  {
    std::lock_guard<std::mutex> lock(m_state_mutex);
    m_refresh_in_progress = false;
  }
  m_state_cv.notify_all();
}

void WeaselTrayIcon::DisableRefresh() {
  std::unique_lock<std::mutex> lock(m_state_mutex);
  m_refresh_enabled = false;
  m_refresh_pending = false;
  DestroyStatusWindow();
  m_state_cv.wait(lock, [this] { return !m_refresh_in_progress; });
}

void WeaselTrayIcon::Refresh(const WeaselTrayIconState& state) {
  UpdateStatusWindow(state);
  if (!state.display_tray_icon &&
      !state.disabled)  // display notification when deploying
  {
    if (m_mode != INITIAL) {
      RemoveIcon();
      m_mode = INITIAL;
    }
    m_disabled = false;
    return;
  }
  const bool caps_locked = (GetAsyncKeyState(VK_CAPITAL) & 0x0001) != 0;
  WeaselTrayMode mode = state.disabled                    ? DISABLED
                        : (state.ascii_mode && caps_locked) ? CAPS
                        : state.ascii_mode                 ? ASCII
                                                           : ZHUNG;
  /* change icon, when
          1,mode changed
          2,icon changed
          3,both m_schema_zhung_icon and state.current_zhung_icon empty(for
     initialize) 4,both m_schema_ascii_icon and state.current_ascii_icon
     empty(for initialize)
  */
  if (mode != m_mode || m_schema_zhung_icon != state.current_zhung_icon ||
      (m_schema_zhung_icon.empty() && state.current_zhung_icon.empty()) ||
      m_schema_ascii_icon != state.current_ascii_icon ||
      (m_schema_ascii_icon.empty() && state.current_ascii_icon.empty())) {
    ShowIcon();
    m_mode = mode;
    m_schema_zhung_icon = state.current_zhung_icon;
    m_schema_ascii_icon = state.current_ascii_icon;
    if (mode == ASCII) {
      if (m_schema_ascii_icon.empty())
        SetIcon(mode_icon[mode]);
      else
        SetIcon(m_schema_ascii_icon.c_str());
    } else if (mode == ZHUNG) {
      if (m_schema_zhung_icon.empty())
        SetIcon(mode_icon[mode]);
      else
        SetIcon(m_schema_zhung_icon.c_str());
    } else
      SetIcon(mode_icon[mode]);

    if (mode_label[mode] && m_disabled == false) {
      CString info;
      info.LoadStringW(IDS_STR_UNDER_MAINTENANCE);
      ShowBalloon(info, get_weasel_ime_name().c_str());
      m_disabled = true;
    }
    if (m_mode != DISABLED)
      m_disabled = false;
  } else if (!Visible()) {
    ShowIcon();
  }
}
