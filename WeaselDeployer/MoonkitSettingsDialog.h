#pragma once

#include "resource.h"
#include <CDialogDpiAware.h>
#include <rime_levers_api.h>
#include <string>

class UIStyleSettings;

class MoonkitSettingsDialog
    : public CDialogDpiAware<MoonkitSettingsDialog> {
 public:
  enum { IDD = IDD_MOONKIT_SETTINGS };

  MoonkitSettingsDialog(UIStyleSettings* style_settings,
                        RimeSwitcherSettings* switcher_settings);
  ~MoonkitSettingsDialog();

  bool schemas_modified() const { return schemas_modified_; }
  bool user_dir_changed() const { return user_dir_changed_; }
  bool migrate_user_data() const { return migrate_user_data_; }
  const std::wstring& new_user_dir() const { return new_user_dir_; }

 protected:
  BEGIN_MSG_MAP(MoonkitSettingsDialog)
  CHAIN_MSG_MAP(CDialogDpiAware<MoonkitSettingsDialog>)
  MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
  MESSAGE_HANDLER(WM_CLOSE, OnClose)
  MESSAGE_HANDLER(WM_PAINT, OnPaint)
  MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBkgnd)
  MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnCtlColorStatic)
  COMMAND_ID_HANDLER(IDOK, OnOK)
  COMMAND_ID_HANDLER(IDCANCEL, OnCancel)
  COMMAND_ID_HANDLER(IDC_SETTINGS_SCHEMAS, OnSchemas)
  COMMAND_ID_HANDLER(IDC_SETTINGS_STYLE, OnStyle)
  COMMAND_ID_HANDLER(IDC_SETTINGS_USERDIR_OPEN, OnOpenUserDir)
  COMMAND_ID_HANDLER(IDC_SETTINGS_USERDIR_BROWSE, OnBrowseUserDir)
  END_MSG_MAP()

  LRESULT OnInitDialog(UINT, WPARAM, LPARAM, BOOL&);
  LRESULT OnClose(UINT, WPARAM, LPARAM, BOOL&);
  LRESULT OnPaint(UINT, WPARAM, LPARAM, BOOL&);
  LRESULT OnEraseBkgnd(UINT, WPARAM, LPARAM, BOOL&);
  LRESULT OnCtlColorStatic(UINT, WPARAM, LPARAM, BOOL&);
  LRESULT OnOK(WORD, WORD, HWND, BOOL&);
  LRESULT OnCancel(WORD, WORD, HWND, BOOL&);
  LRESULT OnSchemas(WORD, WORD, HWND, BOOL&);
  LRESULT OnStyle(WORD, WORD, HWND, BOOL&);
  LRESULT OnOpenUserDir(WORD, WORD, HWND, BOOL&);
  LRESULT OnBrowseUserDir(WORD, WORD, HWND, BOOL&);

 private:
  RECT DluRect(int x, int y, int w, int h) const;
  std::wstring GetControlText(int control_id) const;
  HFONT CreateUiFont(int point_size, int weight) const;

  UIStyleSettings* style_settings_;
  RimeSwitcherSettings* switcher_settings_;
  RimeLeversApi* api_;
  bool schemas_modified_ = false;
  bool user_dir_changed_ = false;
  bool migrate_user_data_ = true;
  std::wstring new_user_dir_;

  int dpi_ = 96;
  HFONT font_normal_ = nullptr;
  HFONT font_title_ = nullptr;
  HFONT font_subtitle_ = nullptr;
  HFONT font_section_ = nullptr;
  HFONT font_small_ = nullptr;
  HBRUSH brush_bg_ = nullptr;
  HBRUSH brush_card_ = nullptr;
  HBRUSH brush_header_ = nullptr;
  HICON header_icon_ = nullptr;
};
