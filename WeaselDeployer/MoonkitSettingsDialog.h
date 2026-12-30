#pragma once

#include "resource.h"
#include <CDialogDpiAware.h>
#include <rime_levers_api.h>

class UIStyleSettings;

class MoonkitSettingsDialog
    : public CDialogDpiAware<MoonkitSettingsDialog> {
 public:
  enum { IDD = IDD_MOONKIT_SETTINGS };

  MoonkitSettingsDialog(UIStyleSettings* style_settings,
                        RimeSwitcherSettings* switcher_settings);
  ~MoonkitSettingsDialog();

  bool schemas_modified() const { return schemas_modified_; }

 protected:
  BEGIN_MSG_MAP(MoonkitSettingsDialog)
  CHAIN_MSG_MAP(CDialogDpiAware<MoonkitSettingsDialog>)
  MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
  MESSAGE_HANDLER(WM_CLOSE, OnClose)
  COMMAND_ID_HANDLER(IDOK, OnOK)
  COMMAND_ID_HANDLER(IDCANCEL, OnCancel)
  COMMAND_ID_HANDLER(IDC_SETTINGS_SCHEMAS, OnSchemas)
  COMMAND_ID_HANDLER(IDC_SETTINGS_STYLE, OnStyle)
  COMMAND_ID_HANDLER(IDC_SETTINGS_USERDIR_OPEN, OnOpenUserDir)
  END_MSG_MAP()

  LRESULT OnInitDialog(UINT, WPARAM, LPARAM, BOOL&);
  LRESULT OnClose(UINT, WPARAM, LPARAM, BOOL&);
  LRESULT OnOK(WORD, WORD, HWND, BOOL&);
  LRESULT OnCancel(WORD, WORD, HWND, BOOL&);
  LRESULT OnSchemas(WORD, WORD, HWND, BOOL&);
  LRESULT OnStyle(WORD, WORD, HWND, BOOL&);
  LRESULT OnOpenUserDir(WORD, WORD, HWND, BOOL&);

 private:
  UIStyleSettings* style_settings_;
  RimeSwitcherSettings* switcher_settings_;
  RimeLeversApi* api_;
  bool schemas_modified_ = false;
};
