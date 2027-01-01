; The installer of Levism Launcher, after that of Prism Launcher (launcher/program_info/win_install.nsi.in).
; Made by scripts/package.ps1, which gives VERSION, STAGE (the folder with the files), ICON, SIDE (a picture) and OUT.
;
; It installs for one user and needs no administrator, so the launcher can update itself. What is
; removed is what manifest.txt lists: the launcher brings a new one with every update.

Unicode true
ManifestDPIAware true
ManifestSupportedOS Win10
SetCompressor /SOLID lzma
SetFont "Segoe UI" 9
AllowSkipFiles off
RequestExecutionLevel user

!include "FileFunc.nsh"
!include "LogicLib.nsh"
!include "MUI2.nsh"
!include "WinVer.nsh"
!include "x64.nsh"

!define NAME "Levism Launcher"
!define ID "LevismLauncher"
!define EXE "levismlauncher.exe"
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\${ID}"

Name "${NAME}"
OutFile "${OUT}"
InstallDir "$LOCALAPPDATA\Programs\${ID}"
InstallDirRegKey HKCU "Software\${ID}" "InstallDir"
BrandingText "${NAME} ${VERSION}"

!define MUI_ICON "${ICON}"
!define MUI_UNICON "${ICON}"
!define MUI_WELCOMEFINISHPAGE_BITMAP "${SIDE}"
!define MUI_UNWELCOMEFINISHPAGE_BITMAP "${SIDE}"
!define MUI_WELCOMEFINISHPAGE_BITMAP_STRETCH AspectFitHeight
!define MUI_COMPONENTSPAGE_NODESC
!define MUI_FINISHPAGE_RUN "$INSTDIR\${EXE}"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!define MUI_UNCONFIRMPAGE_TEXT_TOP "$(Kept)"
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

; The languages whose texts are complete; others see English
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "Japanese"
!insertmacro MUI_LANGUAGE "SimpChinese"
!insertmacro MUI_LANGUAGE "TradChinese"
!insertmacro MUI_LANGUAGE "Korean"
!insertmacro MUI_LANGUAGE "German"
!insertmacro MUI_LANGUAGE "French"
!insertmacro MUI_LANGUAGE "Spanish"
!insertmacro MUI_LANGUAGE "SpanishInternational"
!insertmacro MUI_LANGUAGE "PortugueseBR"
!insertmacro MUI_LANGUAGE "Russian"

SetFont /LANG=${LANG_JAPANESE} "Yu Gothic UI" 9
SetFont /LANG=${LANG_SIMPCHINESE} "Microsoft YaHei UI" 9
SetFont /LANG=${LANG_TRADCHINESE} "Microsoft JhengHei UI" 9
SetFont /LANG=${LANG_KOREAN} "Malgun Gothic" 9

LangString Running ${LANG_ENGLISH} "Levism Launcher is running. Close it and go on?\n\nAnything it is downloading now is stopped."
LangString StartMenu ${LANG_ENGLISH} "Start menu shortcut"
LangString Desktop ${LANG_ENGLISH} "Desktop shortcut"
LangString System ${LANG_ENGLISH} "Levism Launcher needs 64-bit Windows 10 (version 1903) or later."
LangString Kept ${LANG_ENGLISH} "Your instances, worlds and mods are kept."
LangString Running ${LANG_JAPANESE} "Levism Launcher が起動しています。終了して続けますか？\n\nダウンロード中のものは中断されます。"
LangString StartMenu ${LANG_JAPANESE} "スタートメニューのショートカット"
LangString Desktop ${LANG_JAPANESE} "デスクトップのショートカット"
LangString System ${LANG_JAPANESE} "Levism Launcher には 64 ビット版の Windows 10 (バージョン 1903) 以降が必要です。"
LangString Kept ${LANG_JAPANESE} "起動構成、ワールド、Mod は残ります。"
LangString Running ${LANG_SIMPCHINESE} "Levism Launcher 正在运行。要关闭它并继续吗？\n\n正在进行的下载会中断。"
LangString StartMenu ${LANG_SIMPCHINESE} "开始菜单快捷方式"
LangString Desktop ${LANG_SIMPCHINESE} "桌面快捷方式"
LangString System ${LANG_SIMPCHINESE} "Levism Launcher 需要 64 位 Windows 10（版本 1903）或更高版本。"
LangString Kept ${LANG_SIMPCHINESE} "您的实例、世界和 Mod 会保留。"
LangString Running ${LANG_TRADCHINESE} "Levism Launcher 正在執行。要關閉它並繼續嗎？\n\n進行中的下載會中斷。"
LangString StartMenu ${LANG_TRADCHINESE} "開始功能表捷徑"
LangString Desktop ${LANG_TRADCHINESE} "桌面捷徑"
LangString System ${LANG_TRADCHINESE} "Levism Launcher 需要 64 位元 Windows 10（版本 1903）或更新版本。"
LangString Kept ${LANG_TRADCHINESE} "您的實例、世界和模組會保留。"
LangString Running ${LANG_KOREAN} "Levism Launcher가 실행 중입니다. 종료하고 계속할까요?\n\n진행 중인 다운로드는 중단됩니다."
LangString StartMenu ${LANG_KOREAN} "시작 메뉴 바로 가기"
LangString Desktop ${LANG_KOREAN} "바탕 화면 바로 가기"
LangString System ${LANG_KOREAN} "Levism Launcher에는 64비트 Windows 10(버전 1903) 이상이 필요합니다."
LangString Kept ${LANG_KOREAN} "인스턴스, 세계, 모드는 유지됩니다."
LangString Running ${LANG_GERMAN} "Levism Launcher läuft gerade. Beenden und fortfahren?\n\nLaufende Downloads werden abgebrochen."
LangString StartMenu ${LANG_GERMAN} "Startmenü-Verknüpfung"
LangString Desktop ${LANG_GERMAN} "Desktop-Verknüpfung"
LangString System ${LANG_GERMAN} "Levism Launcher benötigt Windows 10 (Version 1903) oder neuer, 64 Bit."
LangString Kept ${LANG_GERMAN} "Deine Instanzen, Welten und Mods bleiben erhalten."
LangString Running ${LANG_FRENCH} "Levism Launcher est en cours d'exécution. Le fermer et continuer ?\n\nLes téléchargements en cours seront interrompus."
LangString StartMenu ${LANG_FRENCH} "Raccourci dans le menu Démarrer"
LangString Desktop ${LANG_FRENCH} "Raccourci sur le Bureau"
LangString System ${LANG_FRENCH} "Levism Launcher nécessite Windows 10 (version 1903) ou ultérieur, 64 bits."
LangString Kept ${LANG_FRENCH} "Vos instances, mondes et mods sont conservés."
LangString Running ${LANG_SPANISH} "Levism Launcher se está ejecutando. ¿Cerrarlo y continuar?\n\nSe detendrán las descargas en curso."
LangString StartMenu ${LANG_SPANISH} "Acceso directo en el menú Inicio"
LangString Desktop ${LANG_SPANISH} "Acceso directo en el escritorio"
LangString System ${LANG_SPANISH} "Levism Launcher necesita Windows 10 (versión 1903) o posterior de 64 bits."
LangString Kept ${LANG_SPANISH} "Tus instancias, mundos y mods se conservan."
LangString Running ${LANG_SPANISHINTERNATIONAL} "Levism Launcher se está ejecutando. ¿Cerrarlo y continuar?\n\nSe detendrán las descargas en curso."
LangString StartMenu ${LANG_SPANISHINTERNATIONAL} "Acceso directo en el menú Inicio"
LangString Desktop ${LANG_SPANISHINTERNATIONAL} "Acceso directo en el escritorio"
LangString System ${LANG_SPANISHINTERNATIONAL} "Levism Launcher necesita Windows 10 (versión 1903) o posterior de 64 bits."
LangString Kept ${LANG_SPANISHINTERNATIONAL} "Tus instancias, mundos y mods se conservan."
LangString Running ${LANG_PORTUGUESEBR} "O Levism Launcher está em execução. Fechar e continuar?\n\nOs downloads em andamento serão interrompidos."
LangString StartMenu ${LANG_PORTUGUESEBR} "Atalho no menu Iniciar"
LangString Desktop ${LANG_PORTUGUESEBR} "Atalho na área de trabalho"
LangString System ${LANG_PORTUGUESEBR} "O Levism Launcher precisa do Windows 10 (versão 1903) ou posterior, 64 bits."
LangString Kept ${LANG_PORTUGUESEBR} "Suas instâncias, mundos e mods são mantidos."
LangString Running ${LANG_RUSSIAN} "Levism Launcher запущен. Закрыть его и продолжить?\n\nТекущие загрузки будут прерваны."
LangString StartMenu ${LANG_RUSSIAN} "Ярлык в меню «Пуск»"
LangString Desktop ${LANG_RUSSIAN} "Ярлык на рабочем столе"
LangString System ${LANG_RUSSIAN} "Для Levism Launcher нужна 64-разрядная Windows 10 (версия 1903) или новее."
LangString Kept ${LANG_RUSSIAN} "Ваши сборки, миры и моды сохранятся."

VIProductVersion "${VERSION}.0"
VIFileVersion "${VERSION}.0"
VIAddVersionKey /LANG=${LANG_ENGLISH} "ProductName" "${NAME}"
VIAddVersionKey /LANG=${LANG_ENGLISH} "FileDescription" "${NAME} Setup"
VIAddVersionKey /LANG=${LANG_ENGLISH} "CompanyName" "Levism"
VIAddVersionKey /LANG=${LANG_ENGLISH} "LegalCopyright" "GPL-3.0-only"
VIAddVersionKey /LANG=${LANG_ENGLISH} "FileVersion" "${VERSION}"
VIAddVersionKey /LANG=${LANG_ENGLISH} "ProductVersion" "${VERSION}"

;--------------------------------
; Shared by the installer and the uninstaller

; Whether a program in $INSTDIR runs: it cannot be opened for writing then.
!macro IfRuns program label
  ${If} ${FileExists} "$INSTDIR\${program}"
    ClearErrors
    FileOpen $0 "$INSTDIR\${program}" a
    ${If} ${Errors}
      Goto ${label}
    ${EndIf}
    FileClose $0
  ${EndIf}
!macroend

!macro Functions un
; Closes the launcher when it runs from $INSTDIR, after asking.
Function ${un}CloseLauncher
  !insertmacro IfRuns "${EXE}" ask
  !insertmacro IfRuns "levi-engine.exe" ask
  Return
ask:
  MessageBox MB_OKCANCEL|MB_ICONEXCLAMATION "$(Running)" /SD IDOK IDOK +2
  Abort
  ; Not with its children: Minecraft can be one
  nsExec::Exec /TIMEOUT=5000 'taskkill /IM ${EXE} /IM levi-engine.exe /F'
  Pop $0
  Sleep 1000
FunctionEnd

; Removes what manifest.txt in $INSTDIR lists, and the copies that updates made.
Function ${un}RemoveFiles
  ClearErrors
  FileOpen $0 "$INSTDIR\manifest.txt" r
  ${IfNot} ${Errors}
    ${Do}
      ClearErrors
      FileRead $0 $1
      ${If} ${Errors}
        ${ExitDo}
      ${EndIf}
      ; Without the end of the line
      ${Do}
        StrCpy $2 $1 1 -1
        ${If} $2 != "$\r"
        ${AndIf} $2 != "$\n"
          ${ExitDo}
        ${EndIf}
        StrCpy $1 $1 -1
      ${Loop}
      ; Only names directly in the folder
      StrCpy $3 ""
      StrCpy $4 0
      ${Do}
        StrCpy $2 $1 1 $4
        ${If} $2 == ""
          ${ExitDo}
        ${EndIf}
        ${If} $2 == "\"
        ${OrIf} $2 == "/"
        ${OrIf} $2 == ":"
        ${OrIf} $2 == "*"
        ${OrIf} $2 == "?"
          StrCpy $3 "no"
        ${EndIf}
        IntOp $4 $4 + 1
      ${Loop}
      ${If} $1 == ""
      ${OrIf} $1 == "."
      ${OrIf} $1 == ".."
      ${OrIf} $1 == "manifest.txt"
      ${OrIf} $3 != ""
        ${Continue}
      ${EndIf}
      ${If} ${FileExists} "$INSTDIR\$1\*.*"
        RMDir /r "$INSTDIR\$1"
      ${Else}
        Delete "$INSTDIR\$1"
      ${EndIf}
    ${Loop}
    FileClose $0
  ${EndIf}
  Delete "$INSTDIR\manifest.txt"

  FindFirst $0 $1 "$INSTDIR\backup_*"
  ${DoWhile} $1 != ""
    ${If} ${FileExists} "$INSTDIR\$1\${EXE}"
      RMDir /r "$INSTDIR\$1"
    ${EndIf}
    FindNext $0 $1
  ${Loop}
  FindClose $0
FunctionEnd
!macroend
!insertmacro Functions ""
!insertmacro Functions "un."

;--------------------------------

Section "${NAME}"
  SectionIn RO

  Call CloseLauncher
  ${If} ${FileExists} "$INSTDIR\${EXE}"
    Call RemoveFiles ; of the version before
  ${EndIf}

  SetOutPath "$INSTDIR"
  File /r "${STAGE}\*.*"
  WriteUninstaller "$INSTDIR\uninstall.exe"

  WriteRegStr HKCU "Software\${ID}" "InstallDir" "$INSTDIR"
  ; https://learn.microsoft.com/windows/win32/msi/uninstall-registry-key
  ; The launcher changes DisplayVersion when it updates itself (PrismUpdater.cpp)
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayName" "${NAME}"
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayIcon" "$INSTDIR\${EXE}"
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${UNINST_KEY}" "Publisher" "Levism"
  WriteRegStr HKCU "${UNINST_KEY}" "URLInfoAbout" "https://github.com/liNoyn/LevismLauncher"
  WriteRegStr HKCU "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${UNINST_KEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegStr HKCU "${UNINST_KEY}" "QuietUninstallString" '"$INSTDIR\uninstall.exe" /S'
  ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
  WriteRegDWORD HKCU "${UNINST_KEY}" "EstimatedSize" $0
  WriteRegDWORD HKCU "${UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${UNINST_KEY}" "NoRepair" 1
SectionEnd

Section "$(StartMenu)" SEC_STARTMENU
  CreateShortcut "$SMPROGRAMS\${NAME}.lnk" "$INSTDIR\${EXE}"
SectionEnd

Section /o "$(Desktop)" SEC_DESKTOP
  CreateShortcut "$DESKTOP\${NAME}.lnk" "$INSTDIR\${EXE}"
SectionEnd

Function .onInit
  ${IfNot} ${RunningX64}
  ${OrIfNot} ${AtLeastWin10}
  ${OrIfNot} ${AtLeastBuild} 18362
    MessageBox MB_OK|MB_ICONSTOP "$(System)" /SD IDOK
    Abort
  ${EndIf}
  ${GetParameters} $R0
  ClearErrors
  ${GetOptions} $R0 "/NoShortcuts" $R1
  ${IfNot} ${Errors}
    !insertmacro UnselectSection ${SEC_STARTMENU}
  ${EndIf}
FunctionEnd

;--------------------------------

Section "Uninstall"
  Call un.CloseLauncher
  Call un.RemoveFiles
  Delete "$INSTDIR\uninstall.exe"
  ; Only when nothing of the user is in it
  RMDir "$INSTDIR"

  Delete "$SMPROGRAMS\${NAME}.lnk"
  Delete "$DESKTOP\${NAME}.lnk"
  DeleteRegKey HKCU "${UNINST_KEY}"
  DeleteRegKey HKCU "Software\${ID}"
SectionEnd
