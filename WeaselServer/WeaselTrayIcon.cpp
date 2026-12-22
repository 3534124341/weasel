#include "stdafx.h"
#include "WeaselTrayIcon.h"
#include <atlstr.h>

// nasty
#include <resource.h>

static UINT mode_icon[] = {IDI_ZH, IDI_ZH, IDI_EN, IDI_CAPS, IDI_RELOAD};
static const WCHAR* mode_label[] = {NULL, /*L"中文"*/ NULL, /*L"西文"*/ NULL,
                                    NULL, /*L"大写"*/ L"Under maintenance"};

// Distinct tray uID for the text icon. Windows 11 deduplicates notification
// icons by (process path, uID): two icons sharing uID would silently fail to
// register. The menu resource stays IDR_MENU_POPUP via SetMenuResourceID.
static const UINT TEXT_TRAY_ICON_ID = IDR_MENU_POPUP + 1;

void WeaselTraceLog(const char* msg) {
  CHAR path[MAX_PATH] = {0};
  ExpandEnvironmentStringsA("%TEMP%\\moonkit\\tray_trace.log", path, MAX_PATH);
  FILE* f = NULL;
  if (fopen_s(&f, path, "ab") != 0 || !f)
    return;
  SYSTEMTIME st;
  GetLocalTime(&st);
  fprintf(f, "[%04u-%02u-%02u %02u:%02u:%02u.%03u tid=%lu] %s\n", st.wYear,
          st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
          st.wMilliseconds, GetCurrentThreadId(), msg);
  fclose(f);
}

WeaselTrayIcon::WeaselTrayIcon(weasel::UI& ui)
    : m_style(ui.style()),
      m_status(ui.status()),
      m_mode(INITIAL),
      m_schema_zhung_icon(),
      m_schema_ascii_icon(),
      m_disabled(false) {}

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

  CIcon text_icon;
  text_icon.LoadIconW(IDI_ZH);
  BOOL text_added = m_text_tray.Create(
      hModule, NULL, WM_WEASEL_TRAY_NOTIFY, L"Moonkit 中/英/A", text_icon,
      TEXT_TRAY_ICON_ID, TRUE);
  m_text_tray.SetMenuResourceID(IDR_MENU_POPUP);
  if (hTargetWnd) {
    m_text_tray.SetTargetWnd(hTargetWnd);
  }
  {
    char buf[128];
    sprintf_s(buf, sizeof(buf), "Create: base_added=%d text_added=%d "
              "display_tray_icon=%d",
              (int)bRet, (int)text_added, (int)m_style.display_tray_icon);
    WeaselTraceLog(buf);
  }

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
  m_state_cv.wait(lock, [this] { return !m_refresh_in_progress; });
}

LRESULT WeaselTrayIcon::OnTaskbarCreated(WPARAM wParam, LPARAM lParam) {
  // Explorer dropped every tray icon: re-register both. The text icon follows
  // the active input method; the base icon follows display_tray_icon.
  WeaselTraceLog("OnTaskbarCreated");
  if (m_text_tray_visible)
    m_text_tray.AddIcon();
  else
    m_text_tray.RemoveIcon();
  if (m_style.display_tray_icon)
    AddIcon();
  else
    RemoveIcon();
  return 0;
}

void WeaselTrayIcon::ShowTextIcon(bool show) {
  if (show != m_text_tray_visible)
    WeaselTraceLog(show ? "ShowTextIcon(show)" : "ShowTextIcon(hide)");
  m_text_tray_visible = show;
  if (show)
    m_text_tray.ShowIcon();
  else
    m_text_tray.RemoveIcon();
}

void WeaselTrayIcon::Refresh(const WeaselTrayIconState& state) {
  const bool caps_locked = (GetAsyncKeyState(VK_CAPITAL) & 0x0001) != 0;
  WeaselTrayMode mode = state.disabled                    ? DISABLED
                        : (state.ascii_mode && caps_locked) ? CAPS
                        : state.ascii_mode                 ? ASCII
                                                           : ZHUNG;

  UINT text_icon_id = mode == CAPS    ? IDI_CAPS
                      : mode == ASCII ? IDI_EN
                                      : IDI_ZH;
  HICON text_icon = (HICON)LoadImageW(
      GetModuleHandle(NULL), MAKEINTRESOURCEW(text_icon_id), IMAGE_ICON,
      GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
  if (text_icon != NULL)
    m_text_tray.SetIcon(text_icon);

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
