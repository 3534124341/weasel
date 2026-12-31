#include "stdafx.h"
#include "MoonkitSettingsDialog.h"
#include "DialogIcon.h"
#include "SwitcherSettingsDialog.h"
#include "UIStyleSettings.h"
#include "UIStyleSettingsDialog.h"
#include <WeaselConstants.h>
#include <WeaselStyleKeys.h>
#include <WeaselUtility.h>
#include <shellapi.h>
#include <shlobj.h>
#include <cstring>
#include <filesystem>

namespace {

const weasel::StyleKeyInfo* FindStyleKey(const char* key) {
  for (const auto& info : weasel::GetStyleKeys()) {
    if (strcmp(info.key, key) == 0)
      return &info;
  }
  return nullptr;
}

const wchar_t* Tr(const wchar_t* hans,
                  const wchar_t* hant,
                  const wchar_t* en) {
  switch (weasel::GetUiLang()) {
    case weasel::UiLang::kHant:
      return hant;
    case weasel::UiLang::kEnglish:
      return en;
    case weasel::UiLang::kHans:
    default:
      return hans;
  }
}

std::wstring NormalizeDir(std::wstring path) {
  while (path.size() > 3 &&
         (path.back() == L'\\' || path.back() == L'/')) {
    path.pop_back();
  }
  for (auto& ch : path) {
    if (ch == L'/')
      ch = L'\\';
  }
  return path;
}

bool PathEquals(const std::wstring& a, const std::wstring& b) {
  return _wcsicmp(NormalizeDir(a).c_str(), NormalizeDir(b).c_str()) == 0;
}

bool IsPathUnder(const std::wstring& child, const std::wstring& parent) {
  const std::wstring c = NormalizeDir(child);
  const std::wstring p = NormalizeDir(parent);
  if (c.size() <= p.size())
    return false;
  if (_wcsnicmp(c.c_str(), p.c_str(), p.size()) != 0)
    return false;
  return c[p.size()] == L'\\';
}

bool DirectoryHasEntries(const std::wstring& path) {
  namespace fs = std::filesystem;
  std::error_code ec;
  if (!fs::exists(path, ec) || !fs::is_directory(path, ec))
    return false;
  fs::directory_iterator it(
      path, fs::directory_options::skip_permission_denied, ec);
  return !ec && it != fs::directory_iterator();
}

}  // namespace

MoonkitSettingsDialog::MoonkitSettingsDialog(
    UIStyleSettings* style_settings,
    RimeSwitcherSettings* switcher_settings)
    : style_settings_(style_settings),
      switcher_settings_(switcher_settings),
      api_(nullptr) {
  RimeModule* levers = rime_get_api()->find_module("levers");
  if (levers)
    api_ = reinterpret_cast<RimeLeversApi*>(levers->get_api());
}

MoonkitSettingsDialog::~MoonkitSettingsDialog() {
  for (HFONT font : {font_normal_, font_title_, font_subtitle_, font_section_,
                     font_small_}) {
    if (font)
      DeleteObject(font);
  }
  for (HBRUSH brush : {brush_bg_, brush_card_, brush_header_}) {
    if (brush)
      DeleteObject(brush);
  }
}

HFONT MoonkitSettingsDialog::CreateUiFont(int point_size, int weight) const {
  return CreateFontW(-MulDiv(point_size, dpi_, 72), 0, 0, 0, weight, FALSE,
                     FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                     CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
                     L"Microsoft YaHei UI");
}

RECT MoonkitSettingsDialog::DluRect(int x, int y, int w, int h) const {
  RECT rc = {x, y, x + w, y + h};
  ::MapDialogRect(m_hWnd, &rc);
  return rc;
}

std::wstring MoonkitSettingsDialog::GetControlText(int control_id) const {
  HWND hwnd = GetDlgItem(control_id);
  if (!hwnd)
    return std::wstring();
  const int length = ::GetWindowTextLengthW(hwnd);
  if (length <= 0)
    return std::wstring();
  std::wstring text(static_cast<size_t>(length) + 1, L'\0');
  const int copied = ::GetWindowTextW(hwnd, text.data(), length + 1);
  text.resize(copied > 0 ? copied : 0);
  return text;
}

LRESULT MoonkitSettingsDialog::OnInitDialog(UINT, WPARAM, LPARAM, BOOL&) {
  HDC screen_dc = ::GetDC(nullptr);
  dpi_ = GetDeviceCaps(screen_dc, LOGPIXELSY);
  ::ReleaseDC(nullptr, screen_dc);
  if (dpi_ <= 0)
    dpi_ = 96;

  font_normal_ = CreateUiFont(9, FW_NORMAL);
  font_title_ = CreateUiFont(15, FW_BOLD);
  font_subtitle_ = CreateUiFont(9, FW_NORMAL);
  font_section_ = CreateUiFont(10, FW_SEMIBOLD);
  font_small_ = CreateUiFont(8, FW_NORMAL);
  brush_bg_ = CreateSolidBrush(RGB(244, 247, 245));
  brush_card_ = CreateSolidBrush(RGB(255, 255, 255));
  brush_header_ = CreateSolidBrush(RGB(234, 244, 238));
  header_icon_ = reinterpret_cast<HICON>(LoadImageW(
      GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_DEPLOY), IMAGE_ICON,
      MulDiv(32, dpi_, 96), MulDiv(32, dpi_, 96), LR_SHARED));

  for (int id : {IDC_SETTINGS_SCHEMAS, IDC_SETTINGS_LANGBAR_TEXT,
                 IDC_SETTINGS_INLINE_PREEDIT, IDC_SETTINGS_PAGING_ON_SCROLL,
                 IDC_SETTINGS_STYLE, IDC_SETTINGS_USERDIR,
                 IDC_SETTINGS_USERDIR_BROWSE, IDC_SETTINGS_USERDIR_OPEN,
                 IDOK, IDCANCEL}) {
    if (HWND control = GetDlgItem(id))
      SendMessageW(control, WM_SETFONT,
                   reinterpret_cast<WPARAM>(font_normal_), TRUE);
  }

  weasel::UIStyle style;
  if (style_settings_ && style_settings_->LoadPreviewStyle(&style)) {
    CheckDlgButton(IDC_SETTINGS_LANGBAR_TEXT,
                   style.show_langbar_text ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(IDC_SETTINGS_INLINE_PREEDIT,
                   style.inline_preedit ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(IDC_SETTINGS_PAGING_ON_SCROLL,
                   style.paging_on_scroll ? BST_CHECKED : BST_UNCHECKED);
  }
  ::SetDlgItemTextW(m_hWnd, IDC_SETTINGS_USERDIR,
                    WeaselUserDataPath().wstring().c_str());

  ModifyStyleEx(0, WS_EX_APPWINDOW, SWP_FRAMECHANGED);
  ShowWindow(SW_SHOW);
  InitCtrlRects();
  CenterWindow();
  BringWindowToTop();
  SetDeployerDialogIcon(m_hWnd);
  ::SetForegroundWindow(m_hWnd);
  return TRUE;
}

LRESULT MoonkitSettingsDialog::OnEraseBkgnd(UINT, WPARAM, LPARAM, BOOL&) {
  return 1;
}

LRESULT MoonkitSettingsDialog::OnCtlColorStatic(UINT,
                                                WPARAM wParam,
                                                LPARAM,
                                                BOOL&) {
  HDC hdc = reinterpret_cast<HDC>(wParam);
  SetBkMode(hdc, TRANSPARENT);
  SetTextColor(hdc, RGB(31, 46, 38));
  return reinterpret_cast<LRESULT>(brush_card_);
}

LRESULT MoonkitSettingsDialog::OnPaint(UINT, WPARAM, LPARAM, BOOL&) {
  PAINTSTRUCT ps;
  HDC hdc = ::BeginPaint(m_hWnd, &ps);
  RECT client;
  ::GetClientRect(m_hWnd, &client);
  FillRect(hdc, &client, brush_bg_);

  // Header band.
  RECT header = DluRect(0, 0, 380, 38);
  FillRect(hdc, &header, brush_header_);
  HBRUSH line_brush = CreateSolidBrush(RGB(213, 228, 219));
  RECT line = {header.left, header.bottom - 1, header.right, header.bottom};
  FillRect(hdc, &line, line_brush);
  DeleteObject(line_brush);

  const int icon_size = MulDiv(34, dpi_, 96);
  if (header_icon_) {
    DrawIconEx(hdc, MulDiv(16, dpi_, 96),
               header.top + (header.bottom - header.top - icon_size) / 2,
               header_icon_, icon_size, icon_size, 0, nullptr, DI_NORMAL);
  }

  auto draw_text = [&](const std::wstring& text, const RECT& rc, HFONT font,
                       COLORREF color, UINT flags) {
    HFONT old_font = reinterpret_cast<HFONT>(SelectObject(hdc, font));
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, color);
    RECT target = rc;
    DrawTextW(hdc, text.c_str(), static_cast<int>(text.size()), &target,
              flags);
    SelectObject(hdc, old_font);
  };

  constexpr UINT kLeftCenter =
      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX;
  draw_text(Tr(L"Moonkit 设置", L"Moonkit 設定", L"Moonkit Settings"),
            DluRect(46, 7, 250, 14), font_title_, RGB(23, 49, 31),
            kLeftCenter);
  draw_text(
      Tr(L"输入方案、外观与用户数据", L"輸入方案、外觀與用戶資料",
         L"Input schemes, appearance and user data"),
      DluRect(46, 24, 250, 10), font_subtitle_, RGB(95, 122, 102),
      kLeftCenter);
  draw_text(std::wstring(Tr(L"版本 ", L"版本 ", L"Version ")) +
                u8tow(WEASEL_PRODUCT_VERSION),
            DluRect(270, 12, 94, 10), font_small_, RGB(95, 122, 102),
            DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

  auto draw_card = [&](const RECT& rc) {
    const int radius = MulDiv(14, dpi_, 96);
    HBRUSH shadow = CreateSolidBrush(RGB(229, 237, 232));
    RECT shadow_rc = {rc.left + MulDiv(1, dpi_, 96),
                      rc.top + MulDiv(2, dpi_, 96),
                      rc.right + MulDiv(1, dpi_, 96),
                      rc.bottom + MulDiv(2, dpi_, 96)};
    HBRUSH old_brush = reinterpret_cast<HBRUSH>(
        SelectObject(hdc, GetStockObject(NULL_BRUSH)));
    HPEN old_pen = reinterpret_cast<HPEN>(
        SelectObject(hdc, GetStockObject(NULL_PEN)));
    HBRUSH saved_brush = reinterpret_cast<HBRUSH>(SelectObject(hdc, shadow));
    RoundRect(hdc, shadow_rc.left, shadow_rc.top, shadow_rc.right,
              shadow_rc.bottom, radius, radius);
    SelectObject(hdc, saved_brush);
    DeleteObject(shadow);

    HPEN pen = CreatePen(PS_SOLID, 1, RGB(214, 226, 218));
    SelectObject(hdc, pen);
    SelectObject(hdc, brush_card_);
    RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, radius, radius);
    SelectObject(hdc, old_brush);
    SelectObject(hdc, old_pen);
    DeleteObject(pen);
  };

  const RECT card_schemes = DluRect(14, 40, 352, 46);
  const RECT card_appearance = DluRect(14, 92, 352, 86);
  const RECT card_data = DluRect(14, 184, 352, 56);
  draw_card(card_schemes);
  draw_card(card_appearance);
  draw_card(card_data);

  draw_text(Tr(L"输入方案", L"輸入方案", L"Input schemes"),
            DluRect(30, 47, 220, 10), font_section_, RGB(31, 59, 44),
            kLeftCenter);
  draw_text(
      Tr(L"选择启用的输入方案与切换快捷键",
         L"選擇啟用的輸入方案與切換快捷鍵",
         L"Choose enabled input schemes and switch hotkeys"),
      DluRect(30, 60, 214, 9), font_small_, RGB(95, 122, 102),
      kLeftCenter);

  draw_text(Tr(L"外观与显示", L"外觀與顯示", L"Appearance"),
            DluRect(30, 99, 220, 10), font_section_, RGB(31, 59, 44),
            kLeftCenter);

  draw_text(Tr(L"用户数据", L"用戶資料", L"User data"),
            DluRect(30, 191, 220, 10), font_section_, RGB(31, 59, 44),
            kLeftCenter);
  draw_text(Tr(L"用户目录", L"用戶目錄", L"User folder"),
            DluRect(30, 207, 48, 10), font_normal_, RGB(31, 46, 38),
            kLeftCenter);
  draw_text(
      Tr(L"更改目录会复制现有用户数据并重启输入法服务",
         L"變更目錄會複製現有用戶資料並重新啟動輸入法服務",
         L"Changing the folder copies user data and restarts the service"),
      DluRect(30, 224, 322, 9), font_small_, RGB(95, 122, 102),
      kLeftCenter);

  draw_text(std::wstring(L"Moonkit ") + u8tow(WEASEL_PRODUCT_VERSION),
            DluRect(18, 251, 150, 10), font_small_, RGB(122, 143, 130),
            kLeftCenter);

  ::EndPaint(m_hWnd, &ps);
  return 0;
}

LRESULT MoonkitSettingsDialog::OnClose(UINT, WPARAM, LPARAM, BOOL&) {
  EndDialog(IDCANCEL);
  return 0;
}

LRESULT MoonkitSettingsDialog::OnCancel(WORD, WORD, HWND, BOOL&) {
  EndDialog(IDCANCEL);
  return 0;
}

LRESULT MoonkitSettingsDialog::OnSchemas(WORD, WORD, HWND, BOOL&) {
  if (!switcher_settings_ || !api_)
    return 0;
  SwitcherSettingsDialog dialog(switcher_settings_);
  if (dialog.DoModal() == IDOK)
    schemas_modified_ = true;
  return 0;
}

LRESULT MoonkitSettingsDialog::OnStyle(WORD, WORD, HWND, BOOL&) {
  if (!style_settings_)
    return 0;
  UIStyleSettingsDialog dialog(style_settings_);
  dialog.DoModal();
  return 0;
}

LRESULT MoonkitSettingsDialog::OnBrowseUserDir(WORD, WORD, HWND, BOOL&) {
  BROWSEINFOW info = {};
  info.hwndOwner = m_hWnd;
  info.lpszTitle =
      Tr(L"选择用户目录", L"選擇用戶目錄", L"Choose user folder");
  info.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
  PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&info);
  if (!pidl)
    return 0;
  WCHAR path[MAX_PATH] = {};
  if (SHGetPathFromIDListW(pidl, path))
    ::SetDlgItemTextW(m_hWnd, IDC_SETTINGS_USERDIR, path);
  CoTaskMemFree(pidl);
  return 0;
}

LRESULT MoonkitSettingsDialog::OnOpenUserDir(WORD, WORD, HWND, BOOL&) {
  std::wstring path = GetControlText(IDC_SETTINGS_USERDIR);
  if (path.empty())
    path = WeaselUserDataPath().wstring();
  std::error_code ec;
  if (!std::filesystem::exists(path, ec) ||
      !std::filesystem::is_directory(path, ec)) {
    ::MessageBoxW(m_hWnd, Tr(L"用户目录不存在。", L"用戶目錄不存在。",
                              L"User folder does not exist."),
                  L"Moonkit", MB_ICONWARNING | MB_OK);
    return 0;
  }
  ShellExecuteW(m_hWnd, L"open", path.c_str(), nullptr, nullptr,
                SW_SHOWNORMAL);
  return 0;
}

LRESULT MoonkitSettingsDialog::OnOK(WORD, WORD, HWND, BOOL&) {
  std::wstring user_dir = GetControlText(IDC_SETTINGS_USERDIR);
  const size_t first = user_dir.find_first_not_of(L" \t\r\n");
  const size_t last = user_dir.find_last_not_of(L" \t\r\n");
  if (first == std::wstring::npos) {
    ::MessageBoxW(m_hWnd, Tr(L"用户目录不能为空。", L"用戶目錄不能為空。",
                              L"User folder cannot be empty."),
                  L"Moonkit", MB_ICONWARNING | MB_OK);
    return 0;
  }
  user_dir = NormalizeDir(user_dir.substr(first, last - first + 1));

  const std::wstring current_dir = WeaselUserDataPath().wstring();
  user_dir_changed_ = !PathEquals(user_dir, current_dir);
  if (user_dir_changed_) {
    std::filesystem::path p(user_dir);
    if (!p.is_absolute()) {
      ::MessageBoxW(
          m_hWnd,
          Tr(L"请输入绝对路径。", L"請輸入絕對路徑。",
             L"Please enter an absolute path."),
          L"Moonkit", MB_ICONWARNING | MB_OK);
      return 0;
    }
    if (IsPathUnder(user_dir, current_dir) ||
        IsPathUnder(current_dir, user_dir)) {
      ::MessageBoxW(
          m_hWnd,
          Tr(L"新目录不能位于当前用户目录内部，也不能包含当前用户目录。",
             L"新目錄不能位於目前用戶目錄內部，也不能包含目前用戶目錄。",
             L"The new folder cannot be inside or contain the current user folder."),
          L"Moonkit", MB_ICONWARNING | MB_OK);
      return 0;
    }
    if (DirectoryHasEntries(user_dir)) {
      const int choice = ::MessageBoxW(
          m_hWnd,
          Tr(L"目标目录已存在且不为空。\n\n点击“确定”将直接使用该目录中的现有配置（本次页面的方案/外观修改不会应用）；点击“取消”请重新选择空目录。",
             L"目標目錄已存在且不為空。\n\n點擊「確定」將直接使用該目錄中的現有設定（本次頁面的方案/外觀修改不會套用）；點擊「取消」請重新選擇空目錄。",
             L"The target folder is not empty.\n\nOK uses its existing configuration (scheme/appearance changes on this page are not applied); Cancel lets you choose an empty folder."),
          L"Moonkit", MB_ICONQUESTION | MB_OKCANCEL);
      if (choice != IDOK)
        return 0;
      migrate_user_data_ = false;
    }
  }
  new_user_dir_ = user_dir;

  if (!style_settings_ || !style_settings_->settings()) {
    EndDialog(IDOK);
    return 0;
  }

  const auto apply_bool = [&](const char* key, int control_id) {
    const weasel::StyleKeyInfo* info = FindStyleKey(key);
    if (!info)
      return false;
    const bool checked = IsDlgButtonChecked(control_id) == BST_CHECKED;
    return style_settings_->SetStyleValue(*info, checked ? "true" : "false");
  };

  if (!apply_bool("style/show_langbar_text", IDC_SETTINGS_LANGBAR_TEXT) ||
      !apply_bool("style/inline_preedit", IDC_SETTINGS_INLINE_PREEDIT) ||
      !apply_bool("style/paging_on_scroll", IDC_SETTINGS_PAGING_ON_SCROLL) ||
      !style_settings_->ApplyStylePatches()) {
    ::MessageBoxW(m_hWnd, L"保存设置失败。", L"Moonkit 设置",
                  MB_ICONWARNING | MB_OK);
    return 0;
  }

  EndDialog(IDOK);
  return 0;
}
