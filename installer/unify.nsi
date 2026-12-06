; SPDX-FileCopyrightText: 2026 bgzsdzzl
; SPDX-License-Identifier: LGPL-3.0-or-later
;
; UNIFY Windows installer (NSIS MUI2) — "好看" + uses assets/unify_logo.*
; Requires icons rendered by installer/make_icons.ps1:
;   assets/unify_logo.ico, assets/unify_logo_header.bmp, assets/unify_logo_welcome.bmp
; Build (Windows, NSIS installed):
;   makensis /DPRODUCT_VERSION=0.1 /DSTAGE_DIR=...\stage /DOUT_FILE=UNIFY-Setup-0.1.exe installer\unify.nsi

!ifndef PRODUCT_VERSION
  !define PRODUCT_VERSION "0.4.0"
!endif
!ifndef PRODUCT_NAME
  !define PRODUCT_NAME "UNIFY"
!endif
!ifndef PRODUCT_PUBLISHER
  !define PRODUCT_PUBLISHER "UNIFY"
!endif
!ifndef STAGE_DIR
  !define STAGE_DIR "stage"
!endif
!ifndef OUT_FILE
  !define OUT_FILE "UNIFY-Setup-${PRODUCT_VERSION}.exe"
!endif
!ifndef LOGO_ICO
  !define LOGO_ICO "..\assets\unify_logo.ico"
!endif
!ifndef LOGO_HEADER
  !define LOGO_HEADER "..\assets\unify_logo_header.bmp"
!endif
!ifndef LOGO_WELCOME
  !define LOGO_WELCOME "..\assets\unify_logo_welcome.bmp"
!endif

!include "MUI2.nsh"

Name "${PRODUCT_NAME} ${PRODUCT_VERSION}"
OutFile "${OUT_FILE}"

; ---------- exe 详细信息（Properties → Details / VERSIONINFO）----------
!ifndef VI_VERSION
  !define VI_VERSION "${PRODUCT_VERSION}.0"
!endif
VIProductVersion "${VI_VERSION}"
VIFileVersion "${VI_VERSION}"
VIAddVersionKey "ProductName" "${PRODUCT_NAME}"
VIAddVersionKey "FileDescription" "${PRODUCT_NAME} Setup"
VIAddVersionKey "CompanyName" "${PRODUCT_PUBLISHER}"
VIAddVersionKey "LegalCopyright" "Copyright 2026 bgzsdzzl; LGPL-3.0-or-later + UNIFY Static Linking Exception"
VIAddVersionKey "FileVersion" "${PRODUCT_VERSION}"
VIAddVersionKey "ProductVersion" "${PRODUCT_VERSION}"
VIAddVersionKey "OriginalFilename" "${OUT_FILE}"
VIAddVersionKey "InternalName" "UNIFY-Setup"
VIAddVersionKey "Comments" "${PRODUCT_NAME} Windows installer (NSIS MUI2 + logo)"
InstallDir "$PROGRAMFILES\UNIFY"
InstallDirRegKey HKCU "Software\${PRODUCT_NAME}" ""
RequestExecutionLevel admin
Unicode True
SetCompressor /SOLID lzma

; ---------- 品牌 / 外观 ----------
!define MUI_ICON "${LOGO_ICO}"
!define MUI_UNICON "${LOGO_ICO}"
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_BITMAP "${LOGO_HEADER}"
!define MUI_HEADERIMAGE_RIGHT
!define MUI_HEADERIMAGE_UNBITMAP "${LOGO_HEADER}"
!define MUI_WELCOMEFINISHPAGE_BITMAP "${LOGO_WELCOME}"
!define MUI_UNWELCOMEFINISHPAGE_BITMAP "${LOGO_WELCOME}"
!define MUI_WELCOMEPAGE_TITLE "欢迎安装 ${PRODUCT_NAME}"
!define MUI_WELCOMEPAGE_TEXT "本向导将把 ${PRODUCT_NAME} 统一资产交换格式、CLI 与 C++ SDK 安装到您的计算机。$\r$\n$\r$\n许可：LGPL-3.0-or-later + UNIFY Static Linking Exception。"
!define MUI_FINISHPAGE_TITLE "完成 ${PRODUCT_NAME} 安装"
!define MUI_FINISHPAGE_TEXT "已安装 CLI / SDK / 文档。$\r$\n已附带 SDK 一份（include + lib + cmake + docs）。"
!define MUI_FINISHPAGE_LINK "项目主页"
!define MUI_FINISHPAGE_LINK_LOCATION "https://github.com/bgzsdzzl/unify-format"
!define MUI_FINISHPAGE_NOAUTOCLOSE
!define MUI_ABORTWARNING
BrandingText "${PRODUCT_NAME} ${PRODUCT_VERSION}  ·  LGPL-3.0-or-later + UNIFY Static Linking Exception"

; ---------- 页面 ----------
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${STAGE_DIR}\LICENSE-NOTICE.txt"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_WELCOME
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_UNPAGE_FINISH

; ---------- NSIS MUI 官方顺序：MUI_LANGUAGE 在页面之后 ----------
!insertmacro MUI_LANGUAGE "SimpChinese"
!insertmacro MUI_LANGUAGE "English"

; ---------- 安装内容 ----------
Section "CLI 命令行工具" SEC_CLI
  SectionIn RO
  SetOutPath "$INSTDIR\bin"
  File "${STAGE_DIR}\bin\unify.exe"
  CreateDirectory "$SMPROGRAMS\UNIFY"
  CreateShortCut "$SMPROGRAMS\UNIFY\UNIFY CLI.lnk" "$INSTDIR\bin\unify.exe" "" "$INSTDIR\bin\unify.exe"
  ; PATH 未自动修改；可手动把 "$INSTDIR\bin" 加入 PATH。
SectionEnd

Section "C++ SDK（include + lib + cmake + docs，一份完整 SDK）" SEC_SDK
  SetOutPath "$INSTDIR\sdk\include"
  File /r "${STAGE_DIR}\sdk\include\*.*"
  SetOutPath "$INSTDIR\sdk\lib"
  File /r "${STAGE_DIR}\sdk\lib\*.*"
  SetOutPath "$INSTDIR\sdk\cmake"
  File /r "${STAGE_DIR}\sdk\cmake\*.*"
  SetOutPath "$INSTDIR\sdk\docs"
  File /r "${STAGE_DIR}\sdk\docs\*.*"
  SetOutPath "$INSTDIR\sdk"
  File "${STAGE_DIR}\sdk\README-SDK.txt"
SectionEnd

Section "文档 / 许可 / NOTICE" SEC_DOCS
  SetOutPath "$INSTDIR\share"
  File /r "${STAGE_DIR}\share\*.*"
  SetOutPath "$INSTDIR"
  File "${STAGE_DIR}\LICENSE-NOTICE.txt"
SectionEnd

; ---------- 卸载 ----------
Section "Uninstall"
  Delete "$SMPROGRAMS\UNIFY\UNIFY CLI.lnk"
  Delete "$SMPROGRAMS\UNIFY\Uninstall ${PRODUCT_NAME}.lnk"
  RMDir "$SMPROGRAMS\UNIFY"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir /r "$INSTDIR"
SectionEnd

; 卸载器 + 注册
Section -post
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  CreateShortCut "$SMPROGRAMS\UNIFY\Uninstall ${PRODUCT_NAME}.lnk" "$INSTDIR\Uninstall.exe" "" "$INSTDIR\Uninstall.exe" 0
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\${PRODUCT_NAME}" "DisplayName" "${PRODUCT_NAME}"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\${PRODUCT_NAME}" "DisplayVersion" "${PRODUCT_VERSION}"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\${PRODUCT_NAME}" "Publisher" "${PRODUCT_PUBLISHER}"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\${PRODUCT_NAME}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\${PRODUCT_NAME}" "DisplayIcon" "$INSTDIR\bin\unify.exe"
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\${PRODUCT_NAME}" "NoModify" 1
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\${PRODUCT_NAME}" "NoRepair" 1
  WriteRegStr HKCU "Software\${PRODUCT_NAME}" "InstallDir" "$INSTDIR"
  WriteRegStr HKCU "Software\${PRODUCT_NAME}" "Version" "${PRODUCT_VERSION}"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\${PRODUCT_NAME}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
SectionEnd

!define MUI_UNPAGE_FINISH_TEXT "已卸载 ${PRODUCT_NAME}。"
