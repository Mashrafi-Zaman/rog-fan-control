; ROG Fan Control installer (NSIS)
Unicode true
!include "MUI2.nsh"
!include "x64.nsh"
!include "WordFunc.nsh"
!include "LogicLib.nsh"

!define APP      "ROG Fan Control"
!define EXE      "ROGFanControl.exe"
!define VER      "1.2.1"
!define UNKEY    "Software\Microsoft\Windows\CurrentVersion\Uninstall\ROGFanControl"
!define RUNKEY   "Software\Microsoft\Windows\CurrentVersion\Run"
!define TASK     "ROG Fan Control"

Name "${APP}"
OutFile "ROGFanControl-Setup-${VER}.exe"
InstallDir "$PROGRAMFILES64\${APP}"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
BrandingText "${APP} ${VER}"
VIProductVersion "1.2.1.0"
VIAddVersionKey "ProductName" "${APP}"
VIAddVersionKey "FileDescription" "${APP} Setup"
VIAddVersionKey "FileVersion" "${VER}"
VIAddVersionKey "LegalCopyright" "Unofficial tool, not affiliated with ASUS"

!define MUI_ICON "app.ico"
!define MUI_UNICON "app.ico"
!define MUI_WELCOMEPAGE_TEXT "Fan Boost slider for the ASUS ROG GL553VD, a small replacement for ROG Gaming Center's fan control.$\r$\n$\r$\nIt uses the ASUS ATK Package driver (ATKACPI), so keep $\"ATK Package$\" installed. ROG Gaming Center itself can be uninstalled.$\r$\n$\r$\nClose ROG Gaming Center before continuing."
!define MUI_FINISHPAGE_RUN
!define MUI_FINISHPAGE_RUN_TEXT "Start ${APP} now"
!define MUI_FINISHPAGE_RUN_FUNCTION LaunchApp

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Function .onInit
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "This program needs 64-bit Windows."
    Abort
  ${EndIf}
  SetRegView 64
FunctionEnd

Function LaunchApp
  ; start through Explorer so the app runs as the normal (non-elevated) user
  Exec '"$WINDIR\explorer.exe" "$INSTDIR\${EXE}"'
FunctionEnd

Section "!${APP}" SecMain
  SectionIn RO
  nsExec::Exec 'taskkill /f /im ${EXE}'
  Sleep 500
  SetOutPath "$INSTDIR"
  File "${EXE}"
  File "app.ico"
  WriteUninstaller "$INSTDIR\Uninstall.exe"

  CreateDirectory "$SMPROGRAMS\${APP}"
  CreateShortcut "$SMPROGRAMS\${APP}\${APP}.lnk" "$INSTDIR\${EXE}" "" "$INSTDIR\app.ico"
  CreateShortcut "$SMPROGRAMS\${APP}\Uninstall ${APP}.lnk" "$INSTDIR\Uninstall.exe"

  WriteRegStr HKLM "${UNKEY}" "DisplayName" "${APP}"
  WriteRegStr HKLM "${UNKEY}" "DisplayVersion" "${VER}"
  WriteRegStr HKLM "${UNKEY}" "Publisher" "Unofficial (not ASUS)"
  WriteRegStr HKLM "${UNKEY}" "DisplayIcon" "$INSTDIR\app.ico"
  WriteRegStr HKLM "${UNKEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${UNKEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegDWORD HKLM "${UNKEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNKEY}" "NoRepair" 1
  WriteRegDWORD HKLM "${UNKEY}" "EstimatedSize" 150

  ; v1.2.1: no tray icon and no startup entry any more (remove the one older versions added)
  DeleteRegValue HKLM "${RUNKEY}" "ROGFanControl"
  DeleteRegValue HKCU "${RUNKEY}" "ROGFanControl"

  ; scheduled task: re-applies the saved fan setting at sign-in and after sleep, then exits
  InitPluginsDir
  File "/oname=$PLUGINSDIR\task.xml" "task.xml"
  FileOpen $0 "$PLUGINSDIR\task.xml" r
  FileOpen $1 "$PLUGINSDIR\task16.xml" w
  FileWriteWord $1 0xFEFF
  loop:
    FileRead $0 $2
    StrCmp $2 "" done
    ${WordReplace} $2 "%INSTDIR%" "$INSTDIR" "+" $2
    FileWriteUTF16LE $1 $2
    Goto loop
  done:
  FileClose $0
  FileClose $1
  nsExec::ExecToLog 'schtasks /Delete /TN "${TASK}" /F'
  nsExec::ExecToLog 'schtasks /Create /TN "${TASK}" /XML "$PLUGINSDIR\task16.xml" /F'
  Pop $0
  ${If} $0 != 0
    MessageBox MB_ICONEXCLAMATION "Couldn't create the scheduled task that restores the fan setting after sign-in and sleep (schtasks error $0).$\r$\nThe app itself works; the setting just won't be restored automatically."
  ${EndIf}
SectionEnd

Section "Desktop shortcut" SecDesk
  CreateShortcut "$DESKTOP\${APP}.lnk" "$INSTDIR\${EXE}" "" "$INSTDIR\app.ico"
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SecMain} "The fan control app."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecDesk} "Put a shortcut on the desktop."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Function un.onInit
  SetRegView 64
FunctionEnd

Section "Uninstall"
  nsExec::Exec 'taskkill /f /im ${EXE}'
  Sleep 500
  ExecWait '"$INSTDIR\${EXE}" --reset'
  nsExec::ExecToLog 'schtasks /Delete /TN "${TASK}" /F'
  DeleteRegValue HKLM "${RUNKEY}" "ROGFanControl"
  DeleteRegValue HKCU "${RUNKEY}" "ROGFanControl"
  DeleteRegKey HKLM "${UNKEY}"
  Delete "$DESKTOP\${APP}.lnk"
  RMDir /r "$SMPROGRAMS\${APP}"
  Delete "$INSTDIR\${EXE}"
  Delete "$INSTDIR\app.ico"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
SectionEnd
