#include "stdafx.h"
#include "WeaselTrayIcon.h"
#include <atlstr.h>

// nasty
#include <resource.h>

static UINT mode_icon[] = {IDI_ZH, IDI_ZH, IDI_EN, IDI_CAPS, IDI_RELOAD};
static const WCHAR* mode_label[] = {NULL, /*L"中文"*/ NULL, /*L"西文"*/ NULL,
                                    NULL, /*L"大写"*/ L"Under maintenance"};

static HICON CreateTextModeIcon(wchar_t ch) {
  const int size = GetSystemMetrics(SM_CXSMICON);
  HDC screen = GetDC(NULL);
  HDC dc = CreateCompatibleDC(screen);
  BITMAPINFO bmi = {0};
  bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bmi.bmiHeader.biWidth = size;
  bmi.bmiHeader.biHeight = size;
  bmi.bmiHeader.biPlanes = 1;
  bmi.bmiHeader.biBitCount = 32;
  bmi.bmiHeader.biCompression = BI_RGB;
  void* bits = NULL;
  HBITMAP color = CreateDIBSection(screen, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
  HBITMAP old_color = (HBITMAP)SelectObject(dc, color);
  RECT rect = {0, 0, size, size};
  HBRUSH background = CreateSolidBrush(RGB(240, 247, 241));
  FillRect(dc, &rect, background);
  DeleteObject(background);
  HFONT font = CreateFontW(-size + 2, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                           DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                           ANTIALIASED_QUALITY, DEFAULT_PITCH,
                           L"Microsoft YaHei");
  HFONT old_font = (HFONT)SelectObject(dc, font);
  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, RGB(23, 49, 31));
  DrawTextW(dc, &ch, 1, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  SelectObject(dc, old_font);
  DeleteObject(font);
  SelectObject(dc, old_color);
  DeleteDC(dc);

  HDC mask_dc = CreateCompatibleDC(screen);
  HBITMAP mask = CreateCompatibleBitmap(screen, size, size);
  HBITMAP old_mask = (HBITMAP)SelectObject(mask_dc, mask);
  BitBlt(mask_dc, 0, 0, size, size, NULL, 0, 0, BLACKNESS);
  SelectObject(mask_dc, old_mask);
  DeleteDC(mask_dc);
  ReleaseDC(NULL, screen);

  ICONINFO info = {0};
  info.fIcon = TRUE;
  info.hbmColor = color;
  info.hbmMask = mask;
  return CreateIconIndirect(&info);
}

WeaselTrayIcon::WeaselTrayIcon(weasel::UI& ui)
    : m_style(ui.style()),
      m_status(ui.status()),
      m_mode(INITIAL),
      m_schema_zhung_icon(),
      m_schema_ascii_icon(),
      m_disabled(false),
      m_text_icon(nullptr) {}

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
  AddIcon();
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
  m_state_cv.wait(lock, [this] { return !m_refresh_in_progress; });
}

void WeaselTrayIcon::Refresh(const WeaselTrayIconState& state) {
  const bool caps_locked = (GetAsyncKeyState(VK_CAPITAL) & 0x0001) != 0;
  WeaselTrayMode mode = state.disabled                    ? DISABLED
                        : (state.ascii_mode && caps_locked) ? CAPS
                        : state.ascii_mode                 ? ASCII
                                                           : ZHUNG;
  if (mode == m_mode && Visible())
    return;

  ShowIcon();
  m_mode = mode;
  m_schema_zhung_icon = state.current_zhung_icon;
  m_schema_ascii_icon = state.current_ascii_icon;
  const wchar_t label = mode == ASCII ? L'英' : (mode == CAPS ? L'A' : L'中');
  if (m_text_icon)
    DestroyIcon(m_text_icon);
  m_text_icon = CreateTextModeIcon(label);
  if (m_text_icon)
    SetIcon(m_text_icon);
  else
    SetIcon(mode_icon[mode]);

  if (mode_label[mode] && m_disabled == false) {
    CString info;
    info.LoadStringW(IDS_STR_UNDER_MAINTENANCE);
    ShowBalloon(info, get_weasel_ime_name().c_str());
    m_disabled = true;
  }
  if (m_mode != DISABLED)
    m_disabled = false;
}
