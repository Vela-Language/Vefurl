; Vefurl NSIS installer script (NSIS 3.10, Unicode)
; Build with build_installer.ps1 or:
;   third_party\nsis\makensis.exe /DAPP_VERSION=<x.y.z> /DROOT=<root> /DOUTDIR=<dist> installer\vefurl.nsi

Unicode true
!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "WordFunc.nsh"

!ifndef APP_VERSION
!define APP_VERSION "0.27.1"
!endif
!ifndef ROOT
!define ROOT ".."
!endif
!ifndef OUTDIR
!define OUTDIR "${ROOT}\dist"
!endif

!define APP_NAME "Vefurl"
!define APP_EXE "vefurl.exe"
!define APP_PUBLISHER "Vefurl Project"
!define APP_REGKEY "Software\Vefurl"
!define APP_UNINSTKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Vefurl"
!define VEFURL_PROGID "Vefurl.Archive"

Name "${APP_NAME} ${APP_VERSION}"
Caption "$(APP_CAPTION)"
OutFile "${OUTDIR}\Vefurl-Setup-${APP_VERSION}.exe"
InstallDir "$LOCALAPPDATA\Programs\Vefurl"
InstallDirRegKey HKCU "${APP_REGKEY}" "InstallDir"
RequestExecutionLevel user
BrandingText "${APP_NAME}"
SetCompressor /SOLID lzma
SetCompressorDictSize 32

Icon "${ROOT}\assets\vefurl.ico"
UninstallIcon "${ROOT}\assets\vefurl.ico"

VIProductVersion "${APP_VERSION}.0"
VIAddVersionKey /LANG=1033 "ProductName" "${APP_NAME}"
VIAddVersionKey /LANG=1033 "ProductVersion" "${APP_VERSION}"
VIAddVersionKey /LANG=1033 "FileVersion" "${APP_VERSION}"
VIAddVersionKey /LANG=1033 "FileDescription" "Vefurl Setup"
VIAddVersionKey /LANG=1033 "CompanyName" "${APP_PUBLISHER}"
VIAddVersionKey /LANG=1033 "LegalCopyright" "Vela Apache-2.0; miniz MIT; Lucide ISC; nanosvg zlib; 7-Zip Extra LGPL; see THIRD_PARTY_NOTICES.md"
VIAddVersionKey /LANG=2052 "ProductName" "${APP_NAME}"
VIAddVersionKey /LANG=2052 "ProductVersion" "${APP_VERSION}"
VIAddVersionKey /LANG=2052 "FileVersion" "${APP_VERSION}"
VIAddVersionKey /LANG=2052 "FileDescription" "Vefurl 安装程序"
VIAddVersionKey /LANG=2052 "CompanyName" "${APP_PUBLISHER}"
VIAddVersionKey /LANG=2052 "LegalCopyright" "Vela Apache-2.0；miniz MIT；Lucide ISC；nanosvg zlib；7-Zip Extra LGPL；详见 THIRD_PARTY_NOTICES.md"
VIAddVersionKey /LANG=1028 "ProductName" "${APP_NAME}"
VIAddVersionKey /LANG=1028 "ProductVersion" "${APP_VERSION}"
VIAddVersionKey /LANG=1028 "FileVersion" "${APP_VERSION}"
VIAddVersionKey /LANG=1028 "FileDescription" "Vefurl 安裝程式"
VIAddVersionKey /LANG=1028 "CompanyName" "${APP_PUBLISHER}"
VIAddVersionKey /LANG=1028 "LegalCopyright" "Vela Apache-2.0；miniz MIT；Lucide ISC；nanosvg zlib；7-Zip Extra LGPL；詳見 THIRD_PARTY_NOTICES.md"

; Show all three UI languages in the language dialog before installation.
!define MUI_LANGDLL_ALLLANGUAGES
!define MUI_LANGDLL_ALWAYSSHOW
!define MUI_LANGDLL_REGISTRY_ROOT "HKCU"
!define MUI_LANGDLL_REGISTRY_KEY "${APP_REGKEY}"
!define MUI_LANGDLL_REGISTRY_VALUENAME "InstallerLanguage"

!define MUI_ABORTWARNING
!define MUI_ICON "${ROOT}\assets\vefurl.ico"
!define MUI_UNICON "${ROOT}\assets\vefurl.ico"
!define MUI_WELCOMEPAGE_TITLE "$(WELCOME_TITLE)"
!define MUI_WELCOMEPAGE_TEXT "$(WELCOME_TEXT)"
!define MUI_DIRECTORYPAGE_TEXT_TOP "$(DIR_TEXT_TOP)"
!define MUI_FINISHPAGE_TITLE "$(FINISH_TITLE)"
!define MUI_FINISHPAGE_TEXT "$(FINISH_TEXT)"
!define MUI_FINISHPAGE_RUN "$INSTDIR\${APP_EXE}"
!define MUI_FINISHPAGE_RUN_TEXT "$(FINISH_RUN_TEXT)"
!define MUI_FINISHPAGE_SHOWREADME "ms-settings:defaultapps"
!define MUI_FINISHPAGE_SHOWREADME_TEXT "$(FINISH_SETTINGS_TEXT)"
!define MUI_FINISHPAGE_SHOWREADME_NOTCHECKED

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${ROOT}\installer\LICENSE.txt"
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

; The first language is the fallback; the installer asks the user before setup.
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "SimpChinese"
!insertmacro MUI_LANGUAGE "TradChinese"

; ---------------- Localized strings ----------------
LangString APP_CAPTION 1033 "${APP_NAME} ${APP_VERSION} Setup"
LangString APP_CAPTION 2052 "${APP_NAME} ${APP_VERSION} 安装"
LangString APP_CAPTION 1028 "${APP_NAME} ${APP_VERSION} 安裝"
LangString WELCOME_TITLE 1033 "Install Vefurl"
LangString WELCOME_TITLE 2052 "安装 Vefurl"
LangString WELCOME_TITLE 1028 "安裝 Vefurl"
LangString WELCOME_TEXT 1033 "Vefurl is an ultra-lightweight Windows archive manager built with Vela.$\r$\n$\r$\nZIP is handled by its built-in miniz engine; 7Z / TAR / GZIP / BZIP2 / XZ / ZSTD / CAB use the bundled 7-Zip Extra 7za.exe backend. Encrypted ZIP and 7Z archives can be extracted, tested, created and edited.$\r$\n$\r$\nClick Next to continue."
LangString WELCOME_TEXT 2052 "Vefurl 是一个以 Vela 编写的极致轻量 Windows 归档管理器。$\r$\n$\r$\nZIP 由内建 miniz 内核处理；7Z / TAR / GZIP / BZIP2 / XZ / ZSTD / CAB 使用随包 7-Zip Extra 的 7za.exe 后端。支持加密 ZIP 与 7Z 的提取、测试、创建与编辑。$\r$\n$\r$\n点击“下一步”继续安装。"
LangString WELCOME_TEXT 1028 "Vefurl 是一款以 Vela 編寫的極致輕巧 Windows 壓縮檔管理員。$\r$\n$\r$\nZIP 由內建 miniz 核心處理；7Z / TAR / GZIP / BZIP2 / XZ / ZSTD / CAB 使用隨附 7-Zip Extra 的 7za.exe 後端。支援加密 ZIP 與 7Z 的擷取、測試、建立與編輯。$\r$\n$\r$\n按「下一步」繼續安裝。"
LangString DIR_TEXT_TOP 1033 "Choose the folder in which to install Vefurl:"
LangString DIR_TEXT_TOP 2052 "选择 Vefurl 的安装位置："
LangString DIR_TEXT_TOP 1028 "選擇 Vefurl 的安裝位置："
LangString FINISH_TITLE 1033 "Vefurl installation complete"
LangString FINISH_TITLE 2052 "Vefurl 安装完成"
LangString FINISH_TITLE 1028 "Vefurl 安裝完成"
LangString FINISH_TEXT 1033 "Vefurl has been installed on your computer.$\r$\n$\r$\nClick Finish to complete setup. Check the option below to launch Vefurl immediately."
LangString FINISH_TEXT 2052 "Vefurl 已安装到你的电脑。$\r$\n$\r$\n点击“完成”结束安装；可勾选下方选项立即运行 Vefurl。"
LangString FINISH_TEXT 1028 "Vefurl 已安裝到您的電腦。$\r$\n$\r$\n按「完成」結束安裝；可勾選下方選項立即啟動 Vefurl。"
LangString FINISH_RUN_TEXT 1033 "Run Vefurl now"
LangString FINISH_RUN_TEXT 2052 "立即运行 Vefurl"
LangString FINISH_RUN_TEXT 1028 "立即執行 Vefurl"
LangString FINISH_SETTINGS_TEXT 1033 "Open Windows Default Apps settings"
LangString FINISH_SETTINGS_TEXT 2052 "打开 Windows 默认应用设置"
LangString FINISH_SETTINGS_TEXT 1028 "開啟 Windows 預設應用程式設定"
LangString SEC_MAIN 1033 "Vefurl archive manager (required)"
LangString SEC_MAIN 2052 "Vefurl 归档管理器（必需）"
LangString SEC_MAIN 1028 "Vefurl 壓縮檔管理員（必要）"
LangString SEC_DESKTOP 1033 "Desktop shortcut"
LangString SEC_DESKTOP 2052 "桌面快捷方式"
LangString SEC_DESKTOP 1028 "桌面捷徑"
LangString SEC_CONTEXT 1033 "Add Open with Vefurl to archive context menus"
LangString SEC_CONTEXT 2052 "右键菜单添加“用 Vefurl 打开”"
LangString SEC_CONTEXT 1028 "在壓縮檔右鍵選單加入「用 Vefurl 開啟」"
LangString SEC_DEFAULT 1033 "Associate ZIP / 7Z / TAR archives with Vefurl"
LangString SEC_DEFAULT 2052 "将 ZIP / 7Z / TAR 归档关联到 Vefurl"
LangString SEC_DEFAULT 1028 "將 ZIP / 7Z / TAR 壓縮檔關聯到 Vefurl"
LangString DESC_MAIN 1033 "Vefurl GUI and CLI, miniz ZIP engine, 7za multi-format backend, SVG icons, documentation and uninstaller."
LangString DESC_MAIN 2052 "Vefurl 图形界面与命令行、miniz ZIP 内核、7za 多格式后端、SVG 图标、帮助文档与卸载程序。"
LangString DESC_MAIN 1028 "Vefurl 圖形介面與命令列、miniz ZIP 核心、7za 多格式後端、SVG 圖示、說明文件與解除安裝程式。"
LangString DESC_DESKTOP 1033 "Create a Vefurl shortcut on the desktop."
LangString DESC_DESKTOP 2052 "在桌面创建 Vefurl 快捷方式。"
LangString DESC_DESKTOP 1028 "在桌面建立 Vefurl 捷徑。"
LangString DESC_CONTEXT 1033 "Add 'Open with Vefurl' to supported archive files in the context menu. Does not change the default archive manager."
LangString DESC_CONTEXT 2052 "在支持的归档文件右键菜单添加“用 Vefurl 打开”。不会修改默认归档管理器。"
LangString DESC_CONTEXT 1028 "在支援的壓縮檔右鍵選單加入「用 Vefurl 開啟」。不會修改預設壓縮檔管理員。"
LangString DESC_DEFAULT 1033 "Register Vefurl for ZIP, 7Z and TAR files. Windows 10/11 may still ask you to confirm in Default Apps settings."
LangString DESC_DEFAULT 2052 "将 Vefurl 注册为 ZIP、7Z 与 TAR 文件的处理程序；Windows 10/11 可能还需要在默认应用设置中确认一次。"
LangString DESC_DEFAULT 1028 "將 Vefurl 註冊為 ZIP、7Z 與 TAR 檔案的處理程式；Windows 10/11 可能還需要在預設應用程式設定中確認一次。"
LangString CONTEXT_OPEN_WITH 1033 "Open with Vefurl"
LangString CONTEXT_OPEN_WITH 2052 "用 Vefurl 打开"
LangString CONTEXT_OPEN_WITH 1028 "用 Vefurl 開啟"
LangString PROGID_DESC 1033 "Vefurl Archive"
LangString PROGID_DESC 2052 "Vefurl 归档文件"
LangString PROGID_DESC 1028 "Vefurl 壓縮檔"
LangString CAPABILITY_DESC 1033 "Lightweight ZIP / 7Z archive manager"
LangString CAPABILITY_DESC 2052 "轻量 ZIP / 7Z 归档管理器"
LangString CAPABILITY_DESC 1028 "輕巧 ZIP / 7Z 壓縮檔管理員"
LangString UNINSTALL_LINK 1033 "Uninstall Vefurl"
LangString UNINSTALL_LINK 2052 "卸载 Vefurl"
LangString UNINSTALL_LINK 1028 "解除安裝 Vefurl"
LangString UPDATE_CONFIRM_TEXT 1033 "An older version of ${APP_NAME} is already installed.$\r$\n$\r$\nThis installer is version ${APP_VERSION}. Click OK to update and overwrite the installed version, or Cancel to exit."
LangString UPDATE_CONFIRM_TEXT 2052 "本机已安装旧版本的 ${APP_NAME}。$\r$\n$\r$\n当前安装程序版本为 ${APP_VERSION}。点击“确定”立即更新并覆盖已安装版本；点击“取消”退出。"
LangString UPDATE_CONFIRM_TEXT 1028 "本機已安裝舊版的 ${APP_NAME}。$\r$\n$\r$\n目前安裝程式版本為 ${APP_VERSION}。按「確定」立即更新並覆寫已安裝版本；按「取消」結束。"

; ---------------- Init ----------------
Function .onInit
    ReadRegStr $R0 HKCU "${APP_REGKEY}" "InstallerLanguage"
    StrCmp $R0 "1033" VefurlUpdateLang
    StrCmp $R0 "2052" VefurlUpdateLang
    StrCmp $R0 "1028" VefurlUpdateLang
    Goto VefurlUpdateLangDone
VefurlUpdateLang:
    StrCpy $LANGUAGE $R0
VefurlUpdateLangDone:
    ReadRegStr $R9 HKCU "${APP_UNINSTKEY}" "DisplayVersion"
    StrCmp $R9 "" 0 VefurlUpdateHaveVersion
    ReadRegStr $R9 HKLM "${APP_UNINSTKEY}" "DisplayVersion"
VefurlUpdateHaveVersion:
    StrCmp $R9 "" VefurlUpdateNormal
    ${VersionCompare} "$R9" "${APP_VERSION}" $R8
    StrCmp $R8 "2" 0 VefurlUpdateNormal
    MessageBox MB_OKCANCEL|MB_ICONQUESTION "$(UPDATE_CONFIRM_TEXT)" /SD IDOK IDOK VefurlUpdateAuto
    Quit
VefurlUpdateAuto:
    ReadRegStr $R0 HKCU "${APP_REGKEY}" "InstallDir"
    StrCmp $R0 "" 0 VefurlUpdateHaveDir
    ReadRegStr $R0 HKCU "${APP_UNINSTKEY}" "InstallLocation"
    StrCmp $R0 "" 0 VefurlUpdateHaveDir
    ReadRegStr $R0 HKLM "${APP_UNINSTKEY}" "InstallLocation"
VefurlUpdateHaveDir:
    StrCmp $R0 "" VefurlUpdateDirDone
    StrCpy $INSTDIR $R0
VefurlUpdateDirDone:
    SetSilent silent
    Return
VefurlUpdateNormal:
    !insertmacro MUI_LANGDLL_DISPLAY
FunctionEnd

Function un.onInit
    !insertmacro MUI_UNGETLANGUAGE
FunctionEnd

; ---------------- Helper macros ----------------
!macro ContextExt EXT
    WriteRegStr HKCU "Software\Classes\SystemFileAssociations\${EXT}\shell\OpenWithVefurl" "" "$(CONTEXT_OPEN_WITH)"
    WriteRegStr HKCU "Software\Classes\SystemFileAssociations\${EXT}\shell\OpenWithVefurl" "Icon" "$INSTDIR\${APP_EXE},0"
    WriteRegStr HKCU "Software\Classes\SystemFileAssociations\${EXT}\shell\OpenWithVefurl\command" "" '"$INSTDIR\${APP_EXE}" "%1"'
!macroend
!macro UNContextExt EXT
    DeleteRegKey HKCU "Software\Classes\SystemFileAssociations\${EXT}\shell\OpenWithVefurl"
!macroend
!macro SupportedType EXT
    WriteRegStr HKCU "Software\Classes\Applications\${APP_EXE}\SupportedTypes" "${EXT}" ""
!macroend
!macro DefaultAssoc EXT
    WriteRegStr HKCU "Software\Classes\${EXT}" "" "${VEFURL_PROGID}"
    WriteRegStr HKCU "Software\Classes\${EXT}\OpenWithProgids" "${VEFURL_PROGID}" ""
    WriteRegStr HKCU "Software\Classes\Vefurl\Capabilities\FileAssociations" "${EXT}" "${VEFURL_PROGID}"
!macroend
!macro UNDefaultAssoc EXT
    DeleteRegValue HKCU "Software\Classes\${EXT}\OpenWithProgids" "${VEFURL_PROGID}"
    ReadRegStr $0 HKCU "Software\Classes\${EXT}" ""
    ${If} $0 == "${VEFURL_PROGID}"
        DeleteRegValue HKCU "Software\Classes\${EXT}" ""
    ${EndIf}
    DeleteRegValue HKCU "Software\Classes\Vefurl\Capabilities\FileAssociations" "${EXT}"
!macroend

; ---------------- Sections ----------------
Section "$(SEC_MAIN)" SecMain
    SectionIn RO
    SetRegView 64
    SetOutPath "$INSTDIR"
    SetOverwrite on
    File "${ROOT}\dist\vefurl.exe"
    File "${ROOT}\dist\vefurl_cli.exe"
    File "${ROOT}\dist\vefurl_zip.pyd"
    File "${ROOT}\dist\python315.dll"
    File "${ROOT}\dist\7za.exe"
    File "${ROOT}\dist\vefurl.ico"
    File "${ROOT}\dist\vefurl_logo_1024.png"
    File /oname=README.md "${ROOT}\README.md"
    File /oname=BENCHMARK.md "${ROOT}\BENCHMARK.md"
    File /oname=THIRD_PARTY_NOTICES.md "${ROOT}\THIRD_PARTY_NOTICES.md"
    File /oname=LICENSE.txt "${ROOT}\LICENSE"
    File /oname=LICENSE-miniz.txt "${ROOT}\third_party\miniz\LICENSE"
    File /oname=LICENSE-nanosvg.txt "${ROOT}\third_party\nanosvg\nanosvg_LICENSE.txt"
    File /oname=LICENSE-lucide.txt "${ROOT}\third_party\lucide\LICENSE.txt"
    File /oname=LICENSE-7zip.txt "${ROOT}\third_party\7zip\License.txt"
    File /oname=LICENSE-vela-Apache2.txt "${ROOT}\third_party\vela\LICENSE.txt"
    SetOutPath "$INSTDIR\icons"
    File "${ROOT}\dist\icons\*.svg"
    SetOutPath "$INSTDIR\tools"
    File "${ROOT}\tools\benchmark.ps1"
    SetOutPath "$INSTDIR"

    ; Application identity for "Open with"
    WriteRegStr HKCU "Software\Classes\Applications\${APP_EXE}" "FriendlyAppName" "${APP_NAME}"
    WriteRegStr HKCU "Software\Classes\Applications\${APP_EXE}\DefaultIcon" "" "$INSTDIR\${APP_EXE},0"
    WriteRegStr HKCU "Software\Classes\Applications\${APP_EXE}\shell\open\command" "" '"$INSTDIR\${APP_EXE}" "%1"'
    !insertmacro SupportedType .zip
    !insertmacro SupportedType .7z
    !insertmacro SupportedType .tar
    !insertmacro SupportedType .gz
    !insertmacro SupportedType .tgz
    !insertmacro SupportedType .bz2
    !insertmacro SupportedType .tbz2
    !insertmacro SupportedType .xz
    !insertmacro SupportedType .txz
    !insertmacro SupportedType .zst
    !insertmacro SupportedType .tzst
    !insertmacro SupportedType .cab
    !insertmacro SupportedType .lzma

    ; Install metadata / uninstaller
    WriteRegStr HKCU "${APP_REGKEY}" "InstallDir" "$INSTDIR"
    WriteRegStr HKCU "${APP_REGKEY}" "InstallerLanguage" "$LANGUAGE"
    WriteRegStr HKCU "${APP_UNINSTKEY}" "DisplayName" "${APP_NAME}"
    WriteRegStr HKCU "${APP_UNINSTKEY}" "DisplayVersion" "${APP_VERSION}"
    WriteRegStr HKCU "${APP_UNINSTKEY}" "Publisher" "${APP_PUBLISHER}"
    WriteRegStr HKCU "${APP_UNINSTKEY}" "DisplayIcon" "$INSTDIR\vefurl.ico"
    WriteRegStr HKCU "${APP_UNINSTKEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "${APP_UNINSTKEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
    WriteRegStr HKCU "${APP_UNINSTKEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
    WriteRegDWORD HKCU "${APP_UNINSTKEY}" "NoModify" 1
    WriteRegDWORD HKCU "${APP_UNINSTKEY}" "NoRepair" 1
    WriteRegDWORD HKCU "${APP_UNINSTKEY}" "EstimatedSize" 2700
    WriteUninstaller "$INSTDIR\Uninstall.exe"

    ; Start menu
    CreateDirectory "$SMPROGRAMS\Vefurl"
    CreateShortCut "$SMPROGRAMS\Vefurl\Vefurl.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\${APP_EXE}" 0
    CreateShortCut "$SMPROGRAMS\Vefurl\$(UNINSTALL_LINK).lnk" "$INSTDIR\Uninstall.exe"
    CreateShortCut "$SMPROGRAMS\Vefurl\README.lnk" "$INSTDIR\README.md"
SectionEnd

Section "$(SEC_DESKTOP)" SecDesktop
    CreateShortCut "$DESKTOP\Vefurl.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\${APP_EXE}" 0
SectionEnd

Section "$(SEC_CONTEXT)" SecContext
    SetRegView 64
    !insertmacro ContextExt .zip
    !insertmacro ContextExt .7z
    !insertmacro ContextExt .tar
    !insertmacro ContextExt .gz
    !insertmacro ContextExt .tgz
    !insertmacro ContextExt .bz2
    !insertmacro ContextExt .tbz2
    !insertmacro ContextExt .xz
    !insertmacro ContextExt .txz
    !insertmacro ContextExt .zst
    !insertmacro ContextExt .tzst
    !insertmacro ContextExt .cab
    !insertmacro ContextExt .lzma
    System::Call 'shell32::SHChangeNotify(i 0x8000000, i 0, p 0, p 0)'
SectionEnd

Section /o "$(SEC_DEFAULT)" SecDefault
    SetRegView 64
    WriteRegStr HKCU "Software\Classes\${VEFURL_PROGID}" "" "$(PROGID_DESC)"
    WriteRegStr HKCU "Software\Classes\${VEFURL_PROGID}\DefaultIcon" "" "$INSTDIR\vefurl.ico"
    WriteRegStr HKCU "Software\Classes\${VEFURL_PROGID}\shell" "" "open"
    WriteRegStr HKCU "Software\Classes\${VEFURL_PROGID}\shell\open\command" "" '"$INSTDIR\${APP_EXE}" "%1"'
    WriteRegStr HKCU "Software\Classes\Vefurl\Capabilities" "ApplicationName" "${APP_NAME}"
    WriteRegStr HKCU "Software\Classes\Vefurl\Capabilities" "ApplicationDescription" "$(CAPABILITY_DESC)"
    WriteRegStr HKCU "Software\Classes\Vefurl\Capabilities" "ApplicationIcon" "$INSTDIR\${APP_EXE},0"
    WriteRegStr HKCU "Software\RegisteredApplications" "Vefurl" "Software\Classes\Vefurl\Capabilities"
    !insertmacro DefaultAssoc .zip
    !insertmacro DefaultAssoc .7z
    !insertmacro DefaultAssoc .tar
    System::Call 'shell32::SHChangeNotify(i 0x8000000, i 0, p 0, p 0)'
SectionEnd

; --------------- Descriptions ----------------
!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
!insertmacro MUI_DESCRIPTION_TEXT ${SecMain} "$(DESC_MAIN)"
!insertmacro MUI_DESCRIPTION_TEXT ${SecDesktop} "$(DESC_DESKTOP)"
!insertmacro MUI_DESCRIPTION_TEXT ${SecContext} "$(DESC_CONTEXT)"
!insertmacro MUI_DESCRIPTION_TEXT ${SecDefault} "$(DESC_DEFAULT)"
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Section "Uninstall"
    SetRegView 64
    DeleteRegKey HKCU "${APP_UNINSTKEY}"
    DeleteRegKey HKCU "${APP_REGKEY}"
    DeleteRegKey HKCU "Software\Classes\Applications\${APP_EXE}"
    DeleteRegKey HKCU "Software\Classes\${VEFURL_PROGID}"
    DeleteRegValue HKCU "Software\RegisteredApplications" "Vefurl"
    !insertmacro UNDefaultAssoc .zip
    !insertmacro UNDefaultAssoc .7z
    !insertmacro UNDefaultAssoc .tar
    DeleteRegKey HKCU "Software\Classes\Vefurl"
    !insertmacro UNContextExt .zip
    !insertmacro UNContextExt .7z
    !insertmacro UNContextExt .tar
    !insertmacro UNContextExt .gz
    !insertmacro UNContextExt .tgz
    !insertmacro UNContextExt .bz2
    !insertmacro UNContextExt .tbz2
    !insertmacro UNContextExt .xz
    !insertmacro UNContextExt .txz
    !insertmacro UNContextExt .zst
    !insertmacro UNContextExt .tzst
    !insertmacro UNContextExt .cab
    !insertmacro UNContextExt .lzma

    Delete "$DESKTOP\Vefurl.lnk"
    Delete "$SMPROGRAMS\Vefurl\Vefurl.lnk"
    Delete "$SMPROGRAMS\Vefurl\$(UNINSTALL_LINK).lnk"
    Delete "$SMPROGRAMS\Vefurl\README.lnk"
    RMDir "$SMPROGRAMS\Vefurl"

    Delete "$INSTDIR\vefurl.exe"
    Delete "$INSTDIR\vefurl_cli.exe"
    Delete "$INSTDIR\vefurl_zip.pyd"
    Delete "$INSTDIR\python315.dll"
    Delete "$INSTDIR\7za.exe"
    Delete "$INSTDIR\vefurl.ico"
    Delete "$INSTDIR\vefurl_logo_1024.png"
    Delete "$INSTDIR\README.md"
    Delete "$INSTDIR\BENCHMARK.md"
    Delete "$INSTDIR\THIRD_PARTY_NOTICES.md"
    Delete "$INSTDIR\LICENSE.txt"
    Delete "$INSTDIR\LICENSE-miniz.txt"
    Delete "$INSTDIR\LICENSE-nanosvg.txt"
    Delete "$INSTDIR\LICENSE-lucide.txt"
    Delete "$INSTDIR\LICENSE-7zip.txt"
    Delete "$INSTDIR\LICENSE-vela-Apache2.txt"
    Delete "$INSTDIR\icons\*.svg"
    RMDir "$INSTDIR\icons"
    Delete "$INSTDIR\tools\benchmark.ps1"
    RMDir "$INSTDIR\tools"
    Delete "$INSTDIR\Uninstall.exe"
    RMDir "$INSTDIR"
SectionEnd
