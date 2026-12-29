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
  // 托盘线程切到普通英文键盘布局：右键菜单把本线程窗口设为前台时，任务栏
  // 不会显示“已禁用输入法”的黑底白叉指示器。
  ::LoadKeyboardLayoutW(L"00000409", KLF_ACTIVATE);

  // Use a shared resource handle: m_tnd.hIcon is reused by AddIcon() when
  // Explorer restarts, so it must outlive this function.
  HICON base_icon = (HICON)LoadImageW(
      hModule, MAKEINTRESOURCEW(IDI_ZH), IMAGE_ICON,
      GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
  BOOL bRet =
      CSystemTray::Create(hModule, NULL, WM_WEASEL_TRAY_NOTIFY,
                          get_weasel_ime_name().c_str(), base_icon,
                          IDR_MENU_POPUP);
  if (hTargetWnd) {
    SetTargetWnd(hTargetWnd);
  }

  // 注册时的图标就是托盘条目上挂的那张图，先给当前主题对应的「中」，
  // 避免在首次刷新之前（或刷新被跳过时）露出旧的三态图标。
  UINT initial_text_icon_id =
      IsSystemDarkMode() ? IDI_TRAY_ZH_DARK : IDI_TRAY_ZH_LIGHT;
  m_text_icon = (HICON)LoadImageW(
      hModule, MAKEINTRESOURCEW(initial_text_icon_id), IMAGE_ICON,
      GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
  BOOL text_added = m_text_tray.Create(
      hModule, NULL, WM_WEASEL_TRAY_NOTIFY, L"Moonkit 中/英/A", m_text_icon,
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
    if (!m_refresh_enabled || !m_pending_state.valid) {
      return;
    }
    // 主题变化等外部刷新可能没有新的 pending 请求，此时沿用最近一次快照；
    // Refresh 内部会重新读取系统亮暗主题并更新文字图标。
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
  if (m_text_tray_visible) {
    m_text_tray.AddIcon();
    _ApplyTextIcon();
  } else {
    m_text_tray.RemoveIcon();
  }
  if (m_style.display_tray_icon)
    AddIcon();
  else
    RemoveIcon();
  return 0;
}

void WeaselTrayIcon::_ApplyTextIcon() {
  if (!m_text_icon)
    return;
  // SetIcon 在内部认为条目隐藏时只记录句柄，所以这里必须在 ShowIcon 之后调用。
  m_text_tray.SetIcon(m_text_icon);
}

void WeaselTrayIcon::ShowTextIcon(bool show) {
  if (show != m_text_tray_visible)
    WeaselTraceLog(show ? "ShowTextIcon(show)" : "ShowTextIcon(hide)");
  m_text_tray_visible = show;
  if (show) {
    // 用 NIM_ADD 重新注册（而不是只清 NIS_HIDDEN 状态）：Windows 11 会把
    // 被置成 NIS_HIDDEN 的图标停放到“隐藏图标”溢出区，只清状态回不到主托盘。
    // AddIcon 在条目仍存在时会先 RemoveIcon 再 NIM_ADD；图标已显示时跳过，
    // 避免定时器每 100ms 重复调用 Shell_NotifyIcon。
    if (!m_text_tray.Visible()) {
      m_text_tray.AddIcon();
      // 重新注册后条目上挂的可能是注册时那张图标，补发当前图标。
      _ApplyTextIcon();
    }
  } else {
    m_text_tray.RemoveIcon();
  }
}

void WeaselTrayIcon::Refresh(const WeaselTrayIconState& state) {
  WeaselTrayMode mode = ZHUNG;
  if (state.disabled)
    mode = DISABLED;
  else if (state.ascii_mode)
    mode = state.caps_locked ? CAPS : ASCII;

  const bool dark_mode = IsSystemDarkMode();
  UINT text_icon_id = dark_mode ? IDI_TRAY_ZH_DARK : IDI_TRAY_ZH_LIGHT;
  if (mode == CAPS)
    text_icon_id = dark_mode ? IDI_TRAY_CAPS_DARK : IDI_TRAY_CAPS_LIGHT;
  else if (mode == ASCII)
    text_icon_id = dark_mode ? IDI_TRAY_EN_DARK : IDI_TRAY_EN_LIGHT;
  HICON text_icon = (HICON)LoadImageW(
      GetModuleHandle(NULL), MAKEINTRESOURCEW(text_icon_id), IMAGE_ICON,
      GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
  if (text_icon != NULL) {
    m_text_icon = text_icon;
    _ApplyTextIcon();
  }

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
