!define APP_NAME "Volume 3"
!ifndef APP_VERSION
!define APP_VERSION "0.2.0"
!endif
!define EXE_NAME "volume-3.exe"
!define UNINSTALL_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Volume3"

Name "${APP_NAME} ${APP_VERSION}"
OutFile "Volume.3_${APP_VERSION}_x64-setup.exe"
InstallDir "$LOCALAPPDATA\Volume 3"
RequestExecutionLevel user
SetCompressor /SOLID lzma
ShowInstDetails show

Icon "..\..\src-tauri\icons\icon.ico"
UninstallIcon "..\..\src-tauri\icons\icon.ico"

Page directory
Page instfiles
UninstPage confirm
UninstPage instfiles

Section "Install Volume 3"
    ; Stop running instance cleanly before overwriting binary
    nsExec::ExecToLog 'taskkill /F /IM volume-3.exe'
    SetOutPath "$INSTDIR"
    File "..\build\volume-3.exe"

    WriteUninstaller "$INSTDIR\Uninstall.exe"

    CreateDirectory "$SMPROGRAMS\Volume 3"
    CreateShortcut "$SMPROGRAMS\Volume 3\Volume 3.lnk" "$INSTDIR\${EXE_NAME}"
    CreateShortcut "$SMPROGRAMS\Volume 3\Uninstall.exe" "$INSTDIR\Uninstall.exe"

    WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayName" "${APP_NAME} (C++ Native)"
    WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayVersion" "${APP_VERSION}"
    WriteRegStr HKCU "${UNINSTALL_KEY}" "Publisher" "Volume 3 Contributors"
    WriteRegStr HKCU "${UNINSTALL_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Run" "Volume 3" '"$INSTDIR\${EXE_NAME}" --minimized'

    Exec '"$INSTDIR\${EXE_NAME}"'
SectionEnd

Section "Uninstall"
    nsExec::ExecToLog 'taskkill /F /IM volume-3.exe'
    DeleteRegValue HKCU "Software\Microsoft\Windows\CurrentVersion\Run" "Volume 3"
    DeleteRegKey HKCU "${UNINSTALL_KEY}"
    Delete "$SMPROGRAMS\Volume 3\Volume 3.lnk"
    Delete "$SMPROGRAMS\Volume 3\Uninstall.exe"
    RMDir "$SMPROGRAMS\Volume 3"
    Delete "$INSTDIR\${EXE_NAME}"
    Delete "$INSTDIR\Uninstall.exe"
    RMDir "$INSTDIR"
SectionEnd
