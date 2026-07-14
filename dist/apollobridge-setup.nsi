;===============================================
; ApolloBridge Installer — NSIS Script
; Build:  makensis apollobridge-setup.nsi
;===============================================

Unicode True
ManifestDPIAware True

;--- Metadata ---
!define PRODUCT_NAME "ApolloBridge"
!define PRODUCT_VERSION "1.0.0"
!define PRODUCT_PUBLISHER "LaVerdiere Studio"
!define PRODUCT_WEB_SITE "https://apollobridge.io"
!define PRODUCT_DIR_REGKEY "Software\Microsoft\Windows\CurrentVersion\App Paths\${PRODUCT_NAME}.vst3"
!define PRODUCT_UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\${PRODUCT_NAME}"

;--- Paths ---
!define VST3_DIR "$COMMONFILES\VST3\${PRODUCT_NAME}.vst3"
!define CLI_DIR "$DOCUMENTS\${PRODUCT_NAME}"

;--- Compressor ---
SetCompressor /SOLID lzma
SetCompressorDictSize 32

;--- Include ---
!include "MUI2.nsh"
!include "FileFunc.nsh"
!include "LogicLib.nsh"
!include "WinMessages.nsh"

;----------------------------------------------
; General
;----------------------------------------------
Name "${PRODUCT_NAME} ${PRODUCT_VERSION}"
OutFile "ApolloBridge_${PRODUCT_VERSION}_Setup.exe"
InstallDir "$PROGRAMFILES64\${PRODUCT_PUBLISHER}\${PRODUCT_NAME}"
InstallDirRegKey HKLM "${PRODUCT_DIR_REGKEY}" ""
RequestExecutionLevel admin

;----------------------------------------------
; Interface
;----------------------------------------------
!define MUI_ABORTWARNING
!define MUI_HEADERIMAGE
!define MUI_WELCOMEFINISHPAGE_BITMAP "${NSISDIR}\Contrib\Graphics\Wizard\orange.bmp"

;----------------------------------------------
; Pages
;----------------------------------------------
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "LICENSE.txt"
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

;----------------------------------------------
; Sections
;----------------------------------------------

;--- Section: VST3 Plugin ---
Section "VST3 Plugin (required)" SecVST3
    SectionIn RO
    SetOutPath "${VST3_DIR}\Contents\x86_64-win"
    File "apollobridge\ApolloBridge.vst3\Contents\x86_64-win\ApolloBridge.vst3"
    
    WriteRegStr HKLM "${PRODUCT_DIR_REGKEY}" "" "${VST3_DIR}\Contents\x86_64-win\ApolloBridge.vst3"
SectionEnd

;--- Section: CLI Tools ---
Section "CLI Tools (recommended)" SecCLI
    SetOutPath "${CLI_DIR}"
    File "apollobridge\apollo-bridge-cli.py"
    
    ; Create batch wrapper
    FileOpen $0 "$CLI_DIR\apollo-bridge.bat" w
    FileWrite $0 '@echo off$\r$\n'
    FileWrite $0 'python "%~dp0apollo-bridge-cli.py" %*$\r$\n'
    FileWrite $0 'if %ERRORLEVEL% NEQ 0 pause$\r$\n'
    FileClose $0
    
    ; Add to PATH via registry
    ReadRegStr $1 HKLM "SYSTEM\CurrentControlSet\Control\Session Manager\Environment" "Path"
    ${If} $1 != ""
        ${If} $1 != "*${CLI_DIR}*"
            StrCpy $2 "$1;${CLI_DIR}"
            WriteRegExpandStr HKLM "SYSTEM\CurrentControlSet\Control\Session Manager\Environment" "Path" "$2"
            SendMessage ${HWND_BROADCAST} ${WM_WININICHANGE} 0 "STR:Environment" /TIMEOUT=5000
        ${EndIf}
    ${EndIf}
    
    ; Create start menu
    CreateDirectory "$SMPROGRAMS\${PRODUCT_NAME}"
    CreateShortCut "$SMPROGRAMS\${PRODUCT_NAME}\ApolloBridge CLI.lnk" \
        "${CLI_DIR}\apollo-bridge.bat" "" "${CLI_DIR}\apollo-bridge.bat" 0
    CreateShortCut "$SMPROGRAMS\${PRODUCT_NAME}\Uninstall ApolloBridge.lnk" \
        "$INSTDIR\Uninstall.exe"
SectionEnd

;--- Section: Desktop Shortcut ---
Section "Desktop Shortcut" SecDesk
    CreateShortCut "$DESKTOP\ApolloBridge CLI.lnk" \
        "${CLI_DIR}\apollo-bridge.bat" "" "${CLI_DIR}\apollo-bridge.bat" 0
SectionEnd

;--- Section: Firewall Rule ---
Section "Configure Windows Firewall (port 19001)" SecFW
    ; Check if rule already exists
    nsExec::ExecToStack 'netsh advfirewall firewall show rule name="ApolloBridge"'
    Pop $0
    ${If} $0 != 0
        nsExec::Exec 'netsh advfirewall firewall add rule name="ApolloBridge" dir=in action=allow protocol=TCP localport=19001 profile=any description="Allow ApolloBridge network commands"'
    ${EndIf}
SectionEnd

;----------------------------------------------
; Descriptions
;----------------------------------------------
LangString DESC_SecVST3 ${LANG_ENGLISH} "The ApolloBridge VST3 plugin (required for Studio One integration)"
LangString DESC_SecCLI ${LANG_ENGLISH} "Command-line tools for sending commands to the plugin (Python script + batch file)"
LangString DESC_SecDesk ${LANG_ENGLISH} "Create a shortcut on the desktop"
LangString DESC_SecFW ${LANG_ENGLISH} "Allow ApolloBridge to receive network commands through Windows Firewall"

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
    !insertmacro MUI_DESCRIPTION_TEXT ${SecVST3} $(DESC_SecVST3)
    !insertmacro MUI_DESCRIPTION_TEXT ${SecCLI} $(DESC_SecCLI)
    !insertmacro MUI_DESCRIPTION_TEXT ${SecDesk} $(DESC_SecDesk)
    !insertmacro MUI_DESCRIPTION_TEXT ${SecFW} $(DESC_SecFW)
!insertmacro MUI_FUNCTION_DESCRIPTION_END

;----------------------------------------------
; Installer Functions
;----------------------------------------------
Function .onInit
    ; Check if already installed
    ReadRegStr $0 HKLM "${PRODUCT_UNINST_KEY}" "UninstallString"
    ${If} $0 != ""
        MessageBox MB_ICONEXCLAMATION|MB_YESNO \
            "ApolloBridge is already installed.$\n$\nRemove the existing version before installing?" \
            IDYES uninstall IDNO abort
        uninstall:
            ExecWait '$0 _?=$INSTDIR'
            Goto proceed
        abort:
            Abort
    ${EndIf}
    proceed:
FunctionEnd

;----------------------------------------------
; Uninstaller
;----------------------------------------------
Section Uninstall
    ; Remove VST3
    RMDir /r "${VST3_DIR}"
    DeleteRegKey HKLM "${PRODUCT_DIR_REGKEY}"
    
    ; Remove CLI files
    RMDir /r "${CLI_DIR}"
    
    ; Remove start menu
    RMDir /r "$SMPROGRAMS\${PRODUCT_NAME}"
    
    ; Remove desktop shortcut
    Delete "$DESKTOP\ApolloBridge CLI.lnk"
    
    ; Remove firewall rule (ignore error)
    nsExec::Exec 'netsh advfirewall firewall delete rule name="ApolloBridge"'
    
    ; Remove from PATH (simple approach - rewrite without the CLI_DIR)
    ReadRegStr $1 HKLM "SYSTEM\CurrentControlSet\Control\Session Manager\Environment" "Path"
    ${If} $1 != ""
        Push "${CLI_DIR}"
        Push "$1"
        Call un.StrStr
        Pop $0
        ${If} $0 != ""
            ; Remove CLI_DIR and trailing semicolon
            StrLen $3 "${CLI_DIR}"
            IntOp $3 $3 + 1
            StrCpy $0 $0 $3
            StrCpy $1 $1 "" -$3 ; chop off the match
            WriteRegExpandStr HKLM "SYSTEM\CurrentControlSet\Control\Session Manager\Environment" "Path" "$1"
            SendMessage ${HWND_BROADCAST} ${WM_WININICHANGE} 0 "STR:Environment" /TIMEOUT=5000
        ${EndIf}
    ${EndIf}
    
    ; Remove uninstall key
    Delete "$INSTDIR\Uninstall.exe"
    RMDir "$INSTDIR"
    DeleteRegKey HKLM "${PRODUCT_UNINST_KEY}"
SectionEnd

;----------------------------------------------
; Registry for Add/Remove Programs
;----------------------------------------------
Section -PostInstall
    WriteUninstaller "$INSTDIR\Uninstall.exe"
    WriteRegStr HKLM "${PRODUCT_UNINST_KEY}" "DisplayName" "${PRODUCT_NAME}"
    WriteRegStr HKLM "${PRODUCT_UNINST_KEY}" "UninstallString" "$INSTDIR\Uninstall.exe"
    WriteRegStr HKLM "${PRODUCT_UNINST_KEY}" "DisplayVersion" "${PRODUCT_VERSION}"
    WriteRegStr HKLM "${PRODUCT_UNINST_KEY}" "Publisher" "${PRODUCT_PUBLISHER}"
    WriteRegStr HKLM "${PRODUCT_UNINST_KEY}" "URLInfoAbout" "${PRODUCT_WEB_SITE}"
    WriteRegStr HKLM "${PRODUCT_UNINST_KEY}" "DisplayIcon" "${VST3_DIR}\Contents\x86_64-win\ApolloBridge.vst3,0"
    WriteRegDWORD HKLM "${PRODUCT_UNINST_KEY}" "NoModify" 1
    WriteRegDWORD HKLM "${PRODUCT_UNINST_KEY}" "NoRepair" 1
SectionEnd

;----------------------------------------------
; Helper: StrStr (find substring) - for uninstaller
;----------------------------------------------
Function un.StrStr
    Exch $R1
    Exch 1
    Exch $R2
    Push $R3
    Push $R4
    Push $R5
    StrLen $R3 $R1
    StrLen $R4 $R2
    IntCmp $R3 0 done
    IntCmp $R4 0 done
    StrCpy $R5 0
    loop:
        StrCpy $R0 $R2 $R3 $R5
        StrCmp $R0 $R1 found
        IntOp $R5 $R5 + 1
        IntCmp $R5 $R4 loop done
    done:
        StrCpy $R0 ""
        Goto done2
    found:
        StrCpy $R0 $R2 "" $R5
    done2:
        Pop $R5
        Pop $R4
        Pop $R3
        Pop $R1
        Exch $R0
FunctionEnd