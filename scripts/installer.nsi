; ==============================================================================
; Sentinela Installer - NSIS Installer Script (Windows x64)
; ==============================================================================

!include "MUI2.nsh"
!include "x64.nsh"

!ifndef VERSION
  !define VERSION "0.1.0"
!endif

!ifndef DIST_DIR
  !define DIST_DIR "..\dist"
!endif

Name "Sentinela Installer v${VERSION}"
OutFile "..\sentinela-installer-windows-x64-setup.exe"
InstallDir "$PROGRAMFILES64\SentinelaInstaller"
InstallDirRegKey HKLM "Software\SentinelaInstaller" "Install_Dir"
RequestExecutionLevel admin

!define MUI_ABORTWARNING
!define MUI_ICON "${NSISDIR}\Contrib\Graphics\Icons\modern-install.ico"
!define MUI_UNICON "${NSISDIR}\Contrib\Graphics\Icons\modern-uninstall.ico"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "..\LICENSE"
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES

!define MUI_FINISHPAGE_RUN "$INSTDIR\sentinela-installer-gui.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Run Sentinela Installer now"
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "Portuguese"

Section "Sentinela Installer" SecMain
  SetOutPath "$INSTDIR"
  File /r "${DIST_DIR}\*.*"

  CreateDirectory "$SMPROGRAMS\Sentinela Installer"
  CreateShortcut "$SMPROGRAMS\Sentinela Installer\Sentinela Installer.lnk" "$INSTDIR\sentinela-installer-gui.exe"
  CreateShortcut "$DESKTOP\Sentinela Installer.lnk" "$INSTDIR\sentinela-installer-gui.exe"

  WriteRegStr HKLM "Software\SentinelaInstaller" "Install_Dir" "$INSTDIR"
  WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\SentinelaInstaller" "DisplayName" "Sentinela Installer"
  WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\SentinelaInstaller" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\SentinelaInstaller" "DisplayVersion" "${VERSION}"
  WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\SentinelaInstaller" "Publisher" "Salvador Pontes (teizinh)"
  WriteUninstaller "$INSTDIR\uninstall.exe"
SectionEnd

Section "Uninstall"
  Delete "$SMPROGRAMS\Sentinela Installer\Sentinela Installer.lnk"
  RMDir "$SMPROGRAMS\Sentinela Installer"
  Delete "$DESKTOP\Sentinela Installer.lnk"
  RMDir /r "$INSTDIR"
  DeleteRegKey HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\SentinelaInstaller"
  DeleteRegKey HKLM "Software\SentinelaInstaller"
SectionEnd
