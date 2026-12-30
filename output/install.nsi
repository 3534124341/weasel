; moonkit installation script
!include FileFunc.nsh
!include LogicLib.nsh
!include MUI2.nsh
!include x64.nsh
!include winVer.nsh

Unicode true

;--------------------------------
; General

!ifndef WEASEL_VERSION
!define WEASEL_VERSION 0.1.0
!endif

!ifndef WEASEL_BUILD
!define WEASEL_BUILD 0
!endif

!define WEASEL_ROOT $INSTDIR\moonkit-${WEASEL_VERSION}
!define REG_UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Moonkit"

; The name of the installer
Name "Moonkit ${WEASEL_VERSION}"

; The file to write
OutFile "archives\moonkit-${PRODUCT_VERSION}-installer.exe"

VIProductVersion "${WEASEL_VERSION}.${WEASEL_BUILD}"
VIAddVersionKey /LANG=2052 "ProductName" "Moonkit"
VIAddVersionKey /LANG=2052 "Comments" "Powered by RIME | 中州韻輸入法引擎"
VIAddVersionKey /LANG=2052 "CompanyName" "Moonkit"
VIAddVersionKey /LANG=2052 "LegalCopyright" "Copyleft RIME Developers"
VIAddVersionKey /LANG=2052 "FileDescription" "Moonkit輸入法"
VIAddVersionKey /LANG=2052 "FileVersion" "${WEASEL_VERSION}"

!define MUI_ICON ..\resource\moonkit.ico
SetCompressor /SOLID lzma


; Request application privileges for Windows Vista
RequestExecutionLevel admin

;--------------------------------

; Pages

!insertmacro MUI_PAGE_LICENSE "LICENSE.txt"
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_UNPAGE_FINISH

;--------------------------------

; Languages

!insertmacro MUI_LANGUAGE "TradChinese"
LangString DISPLAYNAME ${LANG_TRADCHINESE} "Moonkit輸入法"
LangString LNKFORMANUAL ${LANG_TRADCHINESE} "【Moonkit】說明書"
LangString LNKFORSETTING ${LANG_TRADCHINESE} "【Moonkit】輸入法設定"
LangString LNKFORDICT ${LANG_TRADCHINESE} "【Moonkit】用戶詞典管理"
LangString LNKFORSYNC ${LANG_TRADCHINESE} "【Moonkit】用戶資料同步"
LangString LNKFORDEPLOY ${LANG_TRADCHINESE} "【Moonkit】重新部署"
LangString LNKFORSERVER ${LANG_TRADCHINESE} "Moonkit算法服務"
LangString LNKFORUSERFOLDER ${LANG_TRADCHINESE} "【Moonkit】用戶文件夾"
LangString LNKFORAPPFOLDER ${LANG_TRADCHINESE} "【Moonkit】程序文件夾"
LangString LNKFORSETUP ${LANG_TRADCHINESE} "【Moonkit】安裝選項"
LangString LNKFORUNINSTALL ${LANG_TRADCHINESE} "卸載Moonkit"
LangString CONFIRMATION ${LANG_TRADCHINESE} "安裝前，請先卸載舊版本的Moonkit。$\n$\n按下「確定」移除舊版本，按下「取消」放棄本次安裝。"
LangString SYSTEMVERSIONNOTOK ${LANG_TRADCHINESE} "您的系统不被支持，最低系統要求:Windows 8.1!"

!insertmacro MUI_LANGUAGE "SimpChinese"
LangString DISPLAYNAME ${LANG_SIMPCHINESE} "Moonkit输入法"
LangString LNKFORMANUAL ${LANG_SIMPCHINESE} "【Moonkit】说明书"
LangString LNKFORSETTING ${LANG_SIMPCHINESE} "【Moonkit】输入法设定"
LangString LNKFORDICT ${LANG_SIMPCHINESE} "【Moonkit】用户词典管理"
LangString LNKFORSYNC ${LANG_SIMPCHINESE} "【Moonkit】用户资料同步"
LangString LNKFORDEPLOY ${LANG_SIMPCHINESE} "【Moonkit】重新部署"
LangString LNKFORSERVER ${LANG_SIMPCHINESE} "Moonkit算法服务"
LangString LNKFORUSERFOLDER ${LANG_SIMPCHINESE} "【Moonkit】用户文件夹"
LangString LNKFORAPPFOLDER ${LANG_SIMPCHINESE} "【Moonkit】程序文件夹"
LangString LNKFORSETUP ${LANG_SIMPCHINESE} "【Moonkit】安装选项"
LangString LNKFORUNINSTALL ${LANG_SIMPCHINESE} "卸载Moonkit"
LangString CONFIRMATION ${LANG_SIMPCHINESE} '安装前，请先卸载旧版本的Moonkit。$\n$\n点击 "确定" 移除旧版本，或点击 "取消" 放弃本次安装。'
LangString SYSTEMVERSIONNOTOK ${LANG_SIMPCHINESE} "您的系統不被支持，最低系统要求:Windows 8.1!"

!insertmacro MUI_LANGUAGE "English"
LangString DISPLAYNAME ${LANG_ENGLISH} "Moonkit"
LangString LNKFORMANUAL ${LANG_ENGLISH} "Moonkit Manual"
LangString LNKFORSETTING ${LANG_ENGLISH} "Moonkit Settings"
LangString LNKFORDICT ${LANG_ENGLISH} "Moonkit Dictionary Manager"
LangString LNKFORSYNC ${LANG_ENGLISH} "Moonkit Sync User Profile"
LangString LNKFORDEPLOY ${LANG_ENGLISH} "Moonkit Deploy"
LangString LNKFORSERVER ${LANG_ENGLISH} "Moonkit Server"
LangString LNKFORUSERFOLDER ${LANG_ENGLISH} "Moonkit User Folder"
LangString LNKFORAPPFOLDER ${LANG_ENGLISH} "Moonkit App Folder"
LangString LNKFORSETUP ${LANG_ENGLISH} "Moonkit Installation Preference"
LangString LNKFORUNINSTALL ${LANG_ENGLISH} "Uninstall Moonkit"
LangString CONFIRMATION ${LANG_ENGLISH} "Before installation, please uninstall the old version of Moonkit.$\n$\nPress 'OK' to remove the old version, or 'Cancel' to abort installation."
LangString SYSTEMVERSIONNOTOK ${LANG_ENGLISH} "Your system not supported, minimium system required: Windows 8.1!"

;--------------------------------

Function .onInit
  ; if not version >= 8.1, quit and MessageBox(if not silent)
  ${IfNot} ${AtLeastWin8.1}
    IfSilent toquit
    MessageBox MB_OK '$(SYSTEMVERSIONNOTOK)'
toquit:
    Quit
  ${EndIf}

  ReadRegStr $R0 HKLM "Software\Moonkit\IME" "InstallDir"
  StrCmp $R0 "" 0 skip
  ; The default installation directory
  ; install x64 build for NativeARM64_WINDOWS11 and NativeAMD64_WINDOWS11
  ${If} ${AtLeastWin11} ; Windows 11 and above
    ${If} ${IsNativeARM64}
      StrCpy $INSTDIR "$PROGRAMFILES64\Rime"
    ${ElseIf} ${IsNativeAMD64}
      StrCpy $INSTDIR "$PROGRAMFILES64\Rime"
    ${Else}
      StrCpy $INSTDIR "$PROGRAMFILES\Rime"
    ${Endif}
  ; install x64 build for NativeAMD64_BELLOW_WINDOWS11
  ${Else} ; Windows 10 or bellow
    ${If} ${IsNativeAMD64}
      StrCpy $INSTDIR "$PROGRAMFILES64\Rime"
    ${Else}
      StrCpy $INSTDIR "$PROGRAMFILES\Rime"
    ${Endif}
  ${Endif}
skip:
  ReadRegStr $R0 HKLM \
  "Software\Microsoft\Windows\CurrentVersion\Uninstall\Moonkit" \
  "UninstallString"
  StrCmp $R0 "" done

  StrCpy $0 "Upgrade"
  IfSilent uninst 0
  MessageBox MB_OKCANCEL|MB_ICONINFORMATION "$(CONFIRMATION)" IDOK uninst
  Abort

uninst:
  ; Backup data directory from previous installation, user files may exist
  ReadRegStr $R1 HKLM SOFTWARE\Moonkit\IME "MoonkitRoot"
  StrCmp $R1 "" call_uninstaller
  IfFileExists $R1\data\*.* 0 call_uninstaller
  CreateDirectory $TEMP\moonkit-backup
  CopyFiles $R1\data\*.* $TEMP\moonkit-backup

call_uninstaller:
  ExecWait '"$R1\MoonkitServer.exe" /quit'
  ; Keep TSF profiles during upgrades so Windows does not add a default IME.
  ; Remove registry keys
  DeleteRegKey HKLM "Software\Moonkit\IME"
  DeleteRegKey HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\Moonkit"
  ; don't redirect on 64 bit system for auto run setting
  ${If} ${IsNativeARM64}
    SetRegView 64
  ${ElseIf} ${IsNativeAMD64}
    SetRegView 64
  ${Endif}
  DeleteRegValue HKLM "Software\Microsoft\Windows\CurrentVersion\Run" "MoonkitServer"
  ; recover back to 32bit view
  SetRegView 32
  ; Remove files and uninstaller
  Delete  "$R1\data\opencc\*.*"
  Delete  "$R1\data\*.*"
  Delete  "$R1\*.*"
  RMDir   "$R1\data\opencc"
  RMDir   "$R1\data"
  RMDir   "$R1"
  SetShellVarContext all
  Delete  "$SMPROGRAMS\$(DISPLAYNAME)\*.*"
  RMDir  "$SMPROGRAMS\$(DISPLAYNAME)"
  Sleep 800

done:
FunctionEnd

; Registry key to check for directory (so if you install again, it will
; overwrite the old one automatically)
InstallDirRegKey HKLM "Software\Moonkit\IME" "InstallDir"

; The stuff to install
Section "Moonkit"

  SectionIn RO

  ; Write the new installation path into the registry
  ; redirect on 64 bit system
  ; HKLM SOFTWARE\WOW6432Node\Rime\Moonkit "InstallDir" "$INSTDIR"
  WriteRegStr HKLM SOFTWARE\Moonkit\IME "InstallDir" "$INSTDIR"

  ; Reset INSTDIR for the new version
  StrCpy $INSTDIR "${WEASEL_ROOT}"

  ; Do not launch the old server again after removing its dependencies.
  ${If} $0 != "Upgrade"
    IfFileExists "$INSTDIR\MoonkitServer.exe" 0 +2
    ExecWait '"$INSTDIR\MoonkitServer.exe" /quit'
  ${EndIf}

  SetOverwrite try
  ; Set output path to the installation directory.
  SetOutPath $INSTDIR

  IfFileExists $TEMP\moonkit-backup\*.* 0 program_files
  CreateDirectory $INSTDIR\data
  CopyFiles $TEMP\moonkit-backup\*.* $INSTDIR\data
  RMDir /r $TEMP\moonkit-backup

  ; Migrate user dictionaries from the legacy shared Rime directory.
  IfFileExists "$APPDATA\Rime\*.userdb" 0 user_migration_done
  CreateDirectory "$APPDATA\Rime\Moonkit"
  CopyFiles "$APPDATA\Rime\*.userdb" "$APPDATA\Rime\Moonkit"
user_migration_done:

program_files:
  File "LICENSE.txt"
  File "README.txt"
  File "7-zip-license.txt"
  File "7z.dll"
  File "7z.exe"
  File "COPYING-curl.txt"
  File "curl.exe"
  File "curl-ca-bundle.crt"
  File "rime-install.bat"
  File "rime-install-config.bat"
  File "start_service.bat"
  File "stop_service.bat"
  File "moonkit.dll"
  ${If} ${RunningX64}
    File "moonkitx64.dll"
  ${EndIf}
  ${If} ${IsNativeARM64}
    File /nonfatal "moonkitARM.dll"
    File /nonfatal "moonkitARM64.dll"
    File /nonfatal "moonkitARM64X.dll"
  ${EndIf}
  ; install x64 build for NativeARM64_WINDOWS11 and NativeAMD64_WINDOWS11
  ${If} ${AtLeastWin11} ; Windows 11 and above
    ${If} ${IsNativeARM64}
      File "MoonkitDeployer.exe"
      File "MoonkitServer.exe"
      File "rime.dll"
    ${ElseIf} ${IsNativeAMD64}
      File "MoonkitDeployer.exe"
      File "MoonkitServer.exe"
      File "rime.dll"
    ${Else}
      File "Win32\MoonkitDeployer.exe"
      File "Win32\MoonkitServer.exe"
      File "Win32\rime.dll"
    ${Endif}
  ; install x64 build for NativeAMD64_BELLOW_WINDOWS11
  ${Else} ; Windows 10 or bellow
    ${If} ${IsNativeAMD64}
      File "MoonkitDeployer.exe"
      File "MoonkitServer.exe"
      File "rime.dll"
    ${Else}
      File "Win32\MoonkitDeployer.exe"
      File "Win32\MoonkitServer.exe"
      File "Win32\rime.dll"
    ${Endif}
  ${Endif}

  File "MoonkitSetup.exe"
  File "MoonkitLanguageProfile.ps1"
  ; shared data files
  SetOutPath $INSTDIR\data
  File "data\*.yaml"
  File /nonfatal "data\*.txt"
  File /nonfatal "data\*.gram"
  ; opencc data files
  SetOutPath $INSTDIR\data\opencc
  File "data\opencc\*.json"
  File "data\opencc\*.ocd*"

  SetOutPath $INSTDIR

  ; test /T flag for zh_TW locale
  StrCpy $R2 "/i"
  ${GetParameters} $R0
  ClearErrors
  ${GetOptions} $R0 "/S" $R1
  IfErrors +2 0
  StrCpy $R2 "/s"
  ${GetOptions} $R0 "/T" $R1
  IfErrors +2 0
  StrCpy $R2 "/t"

  ExecWait '"$INSTDIR\MoonkitSetup.exe" $R2'

  ; Write the uninstall keys for Windows
  WriteRegStr HKLM "${REG_UNINST_KEY}" "DisplayName" "$(DISPLAYNAME)"
  WriteRegStr HKLM "${REG_UNINST_KEY}" "DisplayIcon" '"$INSTDIR\MoonkitServer.exe"'
  WriteRegStr HKLM "${REG_UNINST_KEY}" "DisplayVersion" "${WEASEL_VERSION}.${WEASEL_BUILD}"
  WriteRegStr HKLM "${REG_UNINST_KEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegStr HKLM "${REG_UNINST_KEY}" "Publisher" "Moonkit"
  WriteRegDWORD HKLM "${REG_UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${REG_UNINST_KEY}" "NoRepair" 1
  WriteUninstaller "$INSTDIR\uninstall.exe"

  ; Use an isolated user data directory so official Weasel settings cannot leak in.
  ; Preserve an existing custom user directory on upgrade.
  ReadRegStr $R3 HKCU "Software\Moonkit\IME" "RimeUserDir"
  StrCmp $R3 "" 0 user_dir_ready
  StrCpy $R3 "$APPDATA\Rime\Moonkit"
  WriteRegStr HKCU "Software\Moonkit\IME" "RimeUserDir" "$R3"
user_dir_ready:
  CreateDirectory "$R3"
  SetOutPath "$R3"
  ${IfNot} ${FileExists} "$R3\default.custom.yaml"
    File "data\default.custom.yaml"
  ${EndIf}
  ${IfNot} ${FileExists} "$R3\weasel.custom.yaml"
    File "data\weasel.custom.yaml"
  ${EndIf}
  ${IfNot} ${FileExists} "$R3\moonkit.schema.yaml"
    File "data\moonkit.schema.yaml"
  ${EndIf}
  ${IfNot} ${FileExists} "$R3\moonkit.dict.yaml"
    File "data\moonkit.dict.yaml"
  ${EndIf}
  ${IfNot} ${FileExists} "$R3\custom_phrase.txt"
    File "data\custom_phrase.txt"
  ${EndIf}
  SetOutPath $INSTDIR

  ; run as user...
  IfSilent deploy_silently
  ExecWait "$INSTDIR\MoonkitDeployer.exe /install"
  GoTo deploy_done

  deploy_silently:
  ExecWait "$INSTDIR\MoonkitDeployer.exe /deploy"
  deploy_done:

  ; don't redirect on 64 bit system for auto run setting
  ${If} ${IsNativeARM64}
    SetRegView 64
  ${ElseIf} ${IsNativeAMD64}
    SetRegView 64
  ${Endif}
  ; Write autorun key
  WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Run" "MoonkitServer" "$INSTDIR\MoonkitServer.exe"
  ; Start MoonkitServer
  Exec "$INSTDIR\MoonkitServer.exe"

  GoTo end
  end:

SectionEnd

; Optional section (can be disabled by the user)
Section "Start Menu Shortcuts"
  SetShellVarContext all
  CreateDirectory "$SMPROGRAMS\$(DISPLAYNAME)"
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORMANUAL).lnk" "$INSTDIR\README.txt"
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORSETTING).lnk" "$INSTDIR\MoonkitDeployer.exe" "" "$INSTDIR\MoonkitDeployer.exe" 0
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORDICT).lnk" "$INSTDIR\MoonkitDeployer.exe" "/dict" "$INSTDIR\MoonkitDeployer.exe" 0
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORSYNC).lnk" "$INSTDIR\MoonkitDeployer.exe" "/sync" "$INSTDIR\MoonkitDeployer.exe" 0
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORDEPLOY).lnk" "$INSTDIR\MoonkitDeployer.exe" "/deploy" "$INSTDIR\MoonkitDeployer.exe" 0
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORSERVER).lnk" "$INSTDIR\MoonkitServer.exe" "" "$INSTDIR\MoonkitServer.exe" 0
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORUSERFOLDER).lnk" "$INSTDIR\MoonkitServer.exe" "/userdir" "$SYSDIR\shell32.dll" 126
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORAPPFOLDER).lnk" "$INSTDIR\MoonkitServer.exe" "/moonkitdir" "$SYSDIR\shell32.dll" 19
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORSETUP).lnk" "$INSTDIR\MoonkitSetup.exe" "" "$SYSDIR\shell32.dll" 162
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORUNINSTALL).lnk" "$INSTDIR\uninstall.exe" "" "$INSTDIR\uninstall.exe" 0

SectionEnd

;--------------------------------

; Uninstaller

Section "Uninstall"

  ExecWait '"$INSTDIR\MoonkitServer.exe" /quit'

  ExecWait '"$INSTDIR\MoonkitSetup.exe" /u'

  ; Remove registry keys
  DeleteRegKey HKLM "Software\Moonkit\IME"
  DeleteRegKey HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\Moonkit"
  ; don't redirect on 64 bit system for auto run setting
  ${If} ${IsNativeARM64}
    SetRegView 64
  ${ElseIf} ${IsNativeAMD64}
    SetRegView 64
  ${Endif}
  DeleteRegValue HKLM "Software\Microsoft\Windows\CurrentVersion\Run" "MoonkitServer"

  ; Remove files and uninstaller
  SetOutPath $TEMP
  Delete  "$INSTDIR\data\opencc\*.*"
  Delete  "$INSTDIR\data\*.*"
  Delete  "$INSTDIR\*.*"
  RMDir  "$INSTDIR\data\opencc"
  RMDir  "$INSTDIR\data"
  RMDir  "$INSTDIR"
  SetShellVarContext all
  Delete  "$SMPROGRAMS\$(DISPLAYNAME)\*.*"
  RMDir  "$SMPROGRAMS\$(DISPLAYNAME)"

SectionEnd
