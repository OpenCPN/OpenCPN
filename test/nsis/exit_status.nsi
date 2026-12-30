; SPDX-License-Identifier: GPL-2.0-or-later
; Standalone exit-code regression fixture. No payload or system changes.
Unicode true
RequestExecutionLevel highest
Name "OpenCPN exit status test"
OutFile "${PROBE}"
InstallDir "$TEMP\OpenCPN-NSIS-Test"
!addincludedir "..\..\buildwin\NSIS_Unicode\Include"
!addplugindir "..\..\buildwin\NSIS_Unicode\Plugins"
!include LogicLib.nsh

; Exercise plugin results which cannot be produced by an elevated CI user.
!ifdef TEST_STATUS
  !define UAC_HDR__INC
  !macro UAC_RunElevated
    StrCpy $0 ${TEST_STATUS}
    StrCpy $1 ${TEST_MODE}
    StrCpy $2 ${TEST_EXIT}
    StrCpy $3 ${TEST_ADMIN}
    SetErrorLevel ${TEST_EXIT}
  !macroend
!endif
!include OcpnUac.nsh
Page directory
Page instfiles

Function .onInit
  !insertmacro OCPN_RunElevated
  !ifdef TEST_STATUS
    ${If} $0 != ${TEST_STATUS}
    ${OrIf} $1 != ${TEST_MODE}
    ${OrIf} $2 != ${TEST_EXIT}
    ${OrIf} $3 != ${TEST_ADMIN}
      SetErrorLevel 90
      Quit
    ${EndIf}
  !endif
  ${If} $0 != 0
  ${OrIf} $1 == 1
  ${OrIf} $3 == 0
    Quit
  ${EndIf}
FunctionEnd
Section
  !ifdef FAIL
    Abort
  !endif
SectionEnd
