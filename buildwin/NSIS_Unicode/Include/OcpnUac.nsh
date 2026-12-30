; SPDX-License-Identifier: GPL-2.0-or-later
!include UAC.nsh

; UAC 0.2.4 leaves ERROR_CANCELLED as the process exit code even when
; RunElevated succeeds in an already elevated process (mode 2). Restore
; NSIS's default exit handling so a later abort or failure still propagates.
; Preserve the UAC result registers and the wrapper's child exit code.
!macro OCPN_RunElevated
  !insertmacro UAC_RunElevated
  ${If} $0 == 0
  ${AndIf} $1 == 2
  ${AndIf} $3 != 0
    Push $0
    GetErrorLevel $0
    ${If} $0 == 1223
      SetErrorLevel -1
    ${EndIf}
    Pop $0
  ${EndIf}
!macroend
