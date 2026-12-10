; SPDX-License-Identifier: MIT
; Copyright (c) 2026 Sk Md Jannatul Naeem
; Net Speed Meter installer (NSIS 3).
; Built by scripts/build.sh, which passes VERSION, SRCEXE, ROOT, LICENSE_FILE, PROJECT_URL and OUTFILE.
;
; - Installs for the current user only (no administrator rights needed)
; - Start menu shortcut and an entry in Settings > Apps for uninstalling
; - Lets the user choose "start with Windows" and "check for updates"

Unicode true
ManifestDPIAware true
SetCompressor /SOLID lzma
RequestExecutionLevel user

!ifndef VERSION
  !define VERSION "0.0.0"
!endif
!ifndef DISPLAY_VERSION
  !define DISPLAY_VERSION "${VERSION}"
!endif
!ifndef ROOT
  !define ROOT ".."
!endif
!ifndef SRCEXE
  !define SRCEXE "${ROOT}/build/NetSpeedMeter.exe"
!endif
!ifndef NOTICES_FILE
  !define NOTICES_FILE "${ROOT}/THIRD-PARTY-NOTICES.txt"
!endif
!ifndef LICENSE_FILE
  !define LICENSE_FILE "${ROOT}/LICENSE"
!endif
!ifndef PROJECT_URL
  !define PROJECT_URL ""
!endif
!ifndef OUTFILE
  !define OUTFILE "NetSpeedMeter-Setup.exe"
!endif

!define APP_NAME     "Net Speed Meter"
!define APP_EXE      "NetSpeedMeter.exe"
!define PUBLISHER    "Sk Md Jannatul Naeem"
!define WINDOW_CLASS "NetSpeedMeterWidget"
!define SETTINGS_KEY "Software\NetSpeedMeter"
!define RUN_KEY      "Software\Microsoft\Windows\CurrentVersion\Run"
!define APPROVED_KEY "Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run"
!define UNINST_KEY   "Software\Microsoft\Windows\CurrentVersion\Uninstall\NetSpeedMeter"

!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "FileFunc.nsh"
!include "WinMessages.nsh"
!include "Sections.nsh"

Name "${APP_NAME} v${DISPLAY_VERSION}"
OutFile "${OUTFILE}"
InstallDir "$LOCALAPPDATA\Programs\NetSpeedMeter"
InstallDirRegKey HKCU "${SETTINGS_KEY}" "InstallDir"
BrandingText "${APP_NAME} v${DISPLAY_VERSION} by ${PUBLISHER}"
ShowInstDetails show
ShowUninstDetails show

Var AppWasRunning
Var IsUpgrade

; ---------------------------------------------------------------------------
; Pages
; ---------------------------------------------------------------------------
!define MUI_ICON   "${ROOT}/assets/app.ico"
!define MUI_UNICON "${ROOT}/assets/app.ico"
; Branded pictures (made by assets/make_installer_images.py)
!define MUI_WELCOMEFINISHPAGE_BITMAP   "${ROOT}/installer/welcome.bmp"
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_RIGHT
!define MUI_HEADERIMAGE_BITMAP         "${ROOT}/installer/header.bmp"
!define MUI_ABORTWARNING
!define MUI_COMPONENTSPAGE_SMALLDESC
!define MUI_WELCOMEPAGE_TEXT "This will install ${APP_NAME} v${DISPLAY_VERSION} by ${PUBLISHER} on your computer.$\r$\n$\r$\n${APP_NAME} shows your live download and upload speed, and how much data you have used, in a small widget that stays on top of your screen.$\r$\n$\r$\nNo administrator rights are needed. Click Next to continue."
!define MUI_FINISHPAGE_RUN "$INSTDIR\${APP_EXE}"
!define MUI_FINISHPAGE_RUN_TEXT "Start ${APP_NAME} now"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${LICENSE_FILE}"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

VIProductVersion "${VERSION}.0"
VIAddVersionKey /LANG=${LANG_ENGLISH} "ProductName"     "${APP_NAME}"
VIAddVersionKey /LANG=${LANG_ENGLISH} "FileDescription" "${APP_NAME} Setup"
VIAddVersionKey /LANG=${LANG_ENGLISH} "CompanyName"     "${PUBLISHER}"
VIAddVersionKey /LANG=${LANG_ENGLISH} "LegalCopyright"  "Copyright (c) 2026 ${PUBLISHER}. MIT License."
VIAddVersionKey /LANG=${LANG_ENGLISH} "FileVersion"     "${VERSION}"
VIAddVersionKey /LANG=${LANG_ENGLISH} "ProductVersion"  "${VERSION}"

; ---------------------------------------------------------------------------
; Close a running copy so its files can be replaced or removed
; ---------------------------------------------------------------------------
!macro CloseRunningApp
  StrCpy $R1 0
  ${Do}
    FindWindow $R0 "${WINDOW_CLASS}"
    ${If} $R0 == 0
      ${Break}
    ${EndIf}
    StrCpy $AppWasRunning 1
    SendMessage $R0 ${WM_CLOSE} 0 0 /TIMEOUT=3000
    Sleep 400
    IntOp $R1 $R1 + 1
  ${LoopUntil} $R1 >= 15
  ${If} $AppWasRunning == 1
    Sleep 500
  ${EndIf}
!macroend

; ---------------------------------------------------------------------------
; Install
; ---------------------------------------------------------------------------
Section "${APP_NAME} (required)" SecMain
  SectionIn RO
  !insertmacro CloseRunningApp

  SetOutPath "$INSTDIR"
  File "/oname=${APP_EXE}" "${SRCEXE}"
  File "/oname=LICENSE.txt" "${LICENSE_FILE}"
  File "/oname=THIRD-PARTY-NOTICES.txt" "${NOTICES_FILE}"
  WriteUninstaller "$INSTDIR\Uninstall.exe"

  CreateShortcut "$SMPROGRAMS\${APP_NAME}.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\${APP_EXE}" 0

  ; Choices below are recorded for the app; the optional sections switch them on.
  WriteRegStr   HKCU "${SETTINGS_KEY}" "InstallDir" "$INSTDIR"
  WriteRegDWORD HKCU "${SETTINGS_KEY}" "InstallerSetup" 1
  DeleteRegValue HKCU "${RUN_KEY}" "NetSpeedMeter"

  ; Entry in Settings > Apps > Installed apps
  WriteRegStr   HKCU "${UNINST_KEY}" "DisplayName"          "${APP_NAME}"
  WriteRegStr   HKCU "${UNINST_KEY}" "DisplayVersion"       "${VERSION}"
  WriteRegStr   HKCU "${UNINST_KEY}" "Publisher"            "${PUBLISHER}"
  WriteRegStr   HKCU "${UNINST_KEY}" "DisplayIcon"          "$INSTDIR\${APP_EXE}"
  WriteRegStr   HKCU "${UNINST_KEY}" "InstallLocation"      "$INSTDIR"
  WriteRegStr   HKCU "${UNINST_KEY}" "UninstallString"      '"$INSTDIR\Uninstall.exe"'
  WriteRegStr   HKCU "${UNINST_KEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
  !if "${PROJECT_URL}" != ""
    WriteRegStr HKCU "${UNINST_KEY}" "URLInfoAbout"         "${PROJECT_URL}"
    WriteRegStr HKCU "${UNINST_KEY}" "URLUpdateInfo"        "${PROJECT_URL}/releases"
  !endif
  WriteRegDWORD HKCU "${UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${UNINST_KEY}" "NoRepair" 1
  ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
  IntFmt $0 "0x%08X" $0
  WriteRegDWORD HKCU "${UNINST_KEY}" "EstimatedSize" "$0"
SectionEnd

Section "Start automatically when Windows starts" SecStartup
  WriteRegStr HKCU "${RUN_KEY}" "NetSpeedMeter" '"$INSTDIR\${APP_EXE}"'
  ; A new install turns it on. An update keeps a "Disabled" set in Settings > Apps > Startup.
  ${If} $IsUpgrade != 1
    DeleteRegValue HKCU "${APPROVED_KEY}" "NetSpeedMeter"
  ${EndIf}
SectionEnd

!if "${PROJECT_URL}" != ""
Section "Keep Net Speed Meter up to date automatically" SecUpdates
SectionEnd

; Records the update choice. On an upgrade a ticked box keeps the user's existing settings.
Section "-Update choice"
  ${If} ${SectionIsSelected} ${SecUpdates}
    ${If} $IsUpgrade != 1
      WriteRegDWORD HKCU "${SETTINGS_KEY}" "AutoUpdate" 1
      WriteRegDWORD HKCU "${SETTINGS_KEY}" "AutoInstall" 1
    ${EndIf}
  ${Else}
    WriteRegDWORD HKCU "${SETTINGS_KEY}" "AutoUpdate" 0
    WriteRegDWORD HKCU "${SETTINGS_KEY}" "AutoInstall" 0
  ${EndIf}
SectionEnd
!endif

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SecMain}    "The ${APP_NAME} app and a Start menu shortcut."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecStartup} "Show the speed meter every time you sign in to Windows. You can change this later in the app's menu."
  !if "${PROJECT_URL}" != ""
    !insertmacro MUI_DESCRIPTION_TEXT ${SecUpdates} "Once a day, check GitHub for a new version and install it automatically, after checking it for integrity. No personal data is sent. Change this any time in the app's menu (Updates)."
  !endif
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Function .onInit
  StrCpy $AppWasRunning 0
  StrCpy $IsUpgrade 0
  ; Updating an existing installation (including silent updates started by the app):
  ; keep the user's current choices instead of the defaults.
  ClearErrors
  ReadRegDWORD $0 HKCU "${SETTINGS_KEY}" "InstallerSetup"
  ${If} $0 == 1
    StrCpy $IsUpgrade 1
    ClearErrors
    ReadRegStr $1 HKCU "${RUN_KEY}" "NetSpeedMeter"
    ${If} ${Errors}
      !insertmacro UnselectSection ${SecStartup}
    ${EndIf}
    !if "${PROJECT_URL}" != ""
      ReadRegDWORD $2 HKCU "${SETTINGS_KEY}" "AutoUpdate"
      ${If} $2 != 1
        !insertmacro UnselectSection ${SecUpdates}
      ${EndIf}
    !endif
  ${EndIf}
FunctionEnd

; A silent install (/S) is usually an update: start the app again if it was running.
Function .onInstSuccess
  ${If} ${Silent}
  ${AndIf} $AppWasRunning == 1
    Exec '"$INSTDIR\${APP_EXE}"'
  ${EndIf}
FunctionEnd

; ---------------------------------------------------------------------------
; Uninstall
; ---------------------------------------------------------------------------
Function un.onInit
  StrCpy $AppWasRunning 0
FunctionEnd

Section "Uninstall"
  !insertmacro CloseRunningApp

  Delete "$INSTDIR\${APP_EXE}"
  Delete "$INSTDIR\LICENSE.txt"
  Delete "$INSTDIR\THIRD-PARTY-NOTICES.txt"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir  "$INSTDIR"
  Delete "$SMPROGRAMS\${APP_NAME}.lnk"

  DeleteRegValue HKCU "${RUN_KEY}" "NetSpeedMeter"
  DeleteRegValue HKCU "${APPROVED_KEY}" "NetSpeedMeter"
  DeleteRegKey   HKCU "${SETTINGS_KEY}"
  DeleteRegKey   HKCU "${UNINST_KEY}"

  ; data usage history (only there if the user turned the counter on)
  Delete "$LOCALAPPDATA\NetSpeedMeter\usage.csv"
  Delete "$LOCALAPPDATA\NetSpeedMeter\usage.csv.tmp"
  RMDir  "$LOCALAPPDATA\NetSpeedMeter"
SectionEnd
