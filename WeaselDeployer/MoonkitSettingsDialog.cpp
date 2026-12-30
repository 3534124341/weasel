#include "stdafx.h"
#include "MoonkitSettingsDialog.h"
#include "DialogIcon.h"
#include "SwitcherSettingsDialog.h"
#include "UIStyleSettings.h"
#include "UIStyleSettingsDialog.h"
#include <WeaselConstants.h>
#include <WeaselUtility.h>
#include <shellapi.h>
#include <cstring>

namespace {

const weasel::StyleKeyInfo* FindStyleKey(const char* key) {
  for (const auto& info : weasel::GetStyleKeys()) {
    if (strcmp(info.key, key) == 0)
      return &info;
  }
  return nullptr;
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

MoonkitSettingsDialog::~MoonkitSettingsDialog() {}

LRESULT MoonkitSettingsDialog::OnInitDialog(UINT, WPARAM, LPARAM, BOOL&) {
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
  ::SetDlgItemTextW(
      m_hWnd, IDC_SETTINGS_VERSION,
      (std::wstring(L"Moonkit ") + u8tow(WEASEL_PRODUCT_VERSION)).c_str());

  ModifyStyleEx(0, WS_EX_APPWINDOW, SWP_FRAMECHANGED);
  ShowWindow(SW_SHOW);
  InitCtrlRects();
  CenterWindow();
  BringWindowToTop();
  SetDeployerDialogIcon(m_hWnd);
  ::SetForegroundWindow(m_hWnd);
  return TRUE;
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

LRESULT MoonkitSettingsDialog::OnOpenUserDir(WORD, WORD, HWND, BOOL&) {
  const std::wstring path = WeaselUserDataPath().wstring();
  ShellExecuteW(m_hWnd, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
  return 0;
}

LRESULT MoonkitSettingsDialog::OnOK(WORD, WORD, HWND, BOOL&) {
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
