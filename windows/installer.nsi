; windows/installer.nsi — instalador de Selenographia para Windows 7 en adelante (NSIS 3, se arma en Linux).
; © 2026 Santiago Roland, Sculptor Astro Soft. GNU General Public License, versión 3 o posterior.
;
; No se llama directo: lo arma windows/make-installer.sh, que le pasa
;   APP       selenographia            NAME     Selenographia
;   VERSION   la de src/version.h      SRC      la carpeta que dejó observatorium/windows/make-app.sh
;   ICON      el .ico de la app        OUTFILE  el .exe que se genera
; Así el mismo script sirve para cualquier app de la suite: solo cambian esos valores.
;
; Instala en «Archivos de programa\Sculptor Observatorium\<Nombre>», con el acceso en el menú Inicio
; (carpeta «Sculptor Observatorium», la misma que va a usar el instalador de la suite) y, si se quiere, en el
; escritorio. Aparece en «Agregar o quitar programas». El desinstalador borra solo el programa y después
; pregunta si se borran también los archivos del usuario de esta app (%LOCALAPPDATA%\<app>: preferencias,
; observaciones, caché; por omisión, no). Nunca toca %LOCALAPPDATA%\sculptor-astro-soft (el idioma de la suite).

Unicode true
SetCompressor /SOLID lzma
RequestExecutionLevel admin
ManifestSupportedOS all

!include "MUI2.nsh"
!include "FileFunc.nsh"

!define SUITE    "Sculptor Observatorium"
!define VENDOR   "Sculptor Astro Soft"
!define WEB      "https://sculptor-astro.net/"
; la misma clave que usan las otras apps (y el instalador de la suite): así no se duplican las entradas
!define UNINSTKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\${SUITE} ${NAME}"

Name "${NAME}"
OutFile "${OUTFILE}"
InstallDir "$PROGRAMFILES\${SUITE}\${NAME}"
InstallDirRegKey HKLM "${UNINSTKEY}" "InstallLocation"
BrandingText "${VENDOR}"

VIProductVersion "0.0.0.0"
VIAddVersionKey /LANG=0 "ProductName" "${NAME}"
VIAddVersionKey /LANG=0 "ProductVersion" "${VERSION}"
VIAddVersionKey /LANG=0 "CompanyName" "${VENDOR}"
VIAddVersionKey /LANG=0 "FileDescription" "${NAME} ${VERSION}"
VIAddVersionKey /LANG=0 "FileVersion" "${VERSION}"
VIAddVersionKey /LANG=0 "LegalCopyright" "GPL v3"

!define MUI_ICON   "${ICON}"
!define MUI_UNICON "${ICON}"
!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN "$INSTDIR\bin\${APP}.exe"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${SRC}\LICENSE.txt"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

; El instalador sale en el idioma de Windows si es uno de estos; si no, en inglés.
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "Spanish"
!insertmacro MUI_LANGUAGE "French"
!insertmacro MUI_LANGUAGE "PortugueseBR"

LangString SecProgram   ${LANG_ENGLISH}      "${NAME}"
LangString SecProgram   ${LANG_SPANISH}      "${NAME}"
LangString SecProgram   ${LANG_FRENCH}       "${NAME}"
LangString SecProgram   ${LANG_PORTUGUESEBR} "${NAME}"
LangString SecDesktop   ${LANG_ENGLISH}      "Desktop shortcut"
LangString SecDesktop   ${LANG_SPANISH}      "Acceso en el escritorio"
LangString SecDesktop   ${LANG_FRENCH}       "Raccourci sur le bureau"
LangString SecDesktop   ${LANG_PORTUGUESEBR} "Atalho na área de trabalho"
LangString AskUserFiles ${LANG_ENGLISH}      "Also delete your ${NAME} files (observations, instruments and preferences)?$\r$\n$\r$\n$LOCALAPPDATA\${APP}$\r$\n$\r$\nIf you choose No, they stay on your computer and ${NAME} will find them if you install it again."
LangString AskUserFiles ${LANG_SPANISH}      "¿Borrar también tus archivos de ${NAME} (observaciones, instrumentos y preferencias)?$\r$\n$\r$\n$LOCALAPPDATA\${APP}$\r$\n$\r$\nSi elegís No, quedan en tu computadora y ${NAME} los encuentra si lo volvés a instalar."
LangString AskUserFiles ${LANG_FRENCH}       "Supprimer aussi vos fichiers de ${NAME} (observations, instruments et préférences) ?$\r$\n$\r$\n$LOCALAPPDATA\${APP}$\r$\n$\r$\nSi vous choisissez Non, ils restent sur votre ordinateur et ${NAME} les retrouvera si vous le réinstallez."
LangString AskUserFiles ${LANG_PORTUGUESEBR} "Apagar também os seus arquivos do ${NAME} (observações, instrumentos e preferências)?$\r$\n$\r$\n$LOCALAPPDATA\${APP}$\r$\n$\r$\nSe escolher Não, eles ficam no seu computador e o ${NAME} os encontra se for instalado de novo."

; El programa es de 32 bits: en Windows de 64, $PROGRAMFILES es «Archivos de programa (x86)», como corresponde.
; Los accesos van para todos los usuarios de la computadora.
Function .onInit
    SetShellVarContext all
FunctionEnd

Section "!$(SecProgram)" SecMain
    SectionIn RO
    SetShellVarContext all
    ; al actualizar, lo de la versión anterior se borra antes: así no quedan DLL viejas mezcladas
    RMDir /r "$INSTDIR\bin"
    RMDir /r "$INSTDIR\lib"
    RMDir /r "$INSTDIR\etc"
    RMDir /r "$INSTDIR\share"

    SetOutPath "$INSTDIR"
    File /r /x "test_*.exe" /x "pruebas.cmd" /x "tests" /x "LEEME.txt" "${SRC}\*.*"
    File "/oname=$INSTDIR\${APP}.ico" "${ICON}"

    CreateDirectory "$SMPROGRAMS\${SUITE}"
    CreateShortcut "$SMPROGRAMS\${SUITE}\${NAME}.lnk" "$INSTDIR\bin\${APP}.exe" "" "$INSTDIR\${APP}.ico"

    WriteUninstaller "$INSTDIR\uninstall.exe"
    WriteRegStr   HKLM "${UNINSTKEY}" "DisplayName"          "${NAME}"
    WriteRegStr   HKLM "${UNINSTKEY}" "DisplayVersion"       "${VERSION}"
    WriteRegStr   HKLM "${UNINSTKEY}" "Publisher"            "${VENDOR}"
    WriteRegStr   HKLM "${UNINSTKEY}" "URLInfoAbout"         "${WEB}"
    WriteRegStr   HKLM "${UNINSTKEY}" "DisplayIcon"          "$INSTDIR\${APP}.ico"
    WriteRegStr   HKLM "${UNINSTKEY}" "InstallLocation"      "$INSTDIR"
    WriteRegStr   HKLM "${UNINSTKEY}" "UninstallString"      '"$INSTDIR\uninstall.exe"'
    WriteRegStr   HKLM "${UNINSTKEY}" "QuietUninstallString" '"$INSTDIR\uninstall.exe" /S'
    WriteRegDWORD HKLM "${UNINSTKEY}" "NoModify" 1
    WriteRegDWORD HKLM "${UNINSTKEY}" "NoRepair" 1
    ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
    WriteRegDWORD HKLM "${UNINSTKEY}" "EstimatedSize" $0
SectionEnd

Section "$(SecDesktop)" SecDesk
    SetShellVarContext all
    CreateShortcut "$DESKTOP\${NAME}.lnk" "$INSTDIR\bin\${APP}.exe" "" "$INSTDIR\${APP}.ico"
SectionEnd

Function un.onInit
    SetShellVarContext all
FunctionEnd

Section "Uninstall"
    SetShellVarContext all
    Delete "$SMPROGRAMS\${SUITE}\${NAME}.lnk"
    RMDir  "$SMPROGRAMS\${SUITE}"              ; solo si quedó vacía (las otras apps de la suite la usan)
    Delete "$DESKTOP\${NAME}.lnk"

    RMDir /r "$INSTDIR\bin"
    RMDir /r "$INSTDIR\lib"
    RMDir /r "$INSTDIR\etc"
    RMDir /r "$INSTDIR\share"
    Delete "$INSTDIR\${APP}.ico"
    Delete "$INSTDIR\README.md.txt"
    Delete "$INSTDIR\LICENSE.txt"
    Delete "$INSTDIR\uninstall.exe"
    RMDir  "$INSTDIR"
    RMDir  "$INSTDIR\.."                        ; «Sculptor Observatorium», solo si quedó vacía
    DeleteRegKey HKLM "${UNINSTKEY}"

    ; Los archivos del usuario son del usuario que desinstala (%LOCALAPPDATA% de su cuenta). Se pregunta, y
    ; por omisión se conservan; con /S (sin preguntas) también se conservan.
    SetShellVarContext current
    IfFileExists "$LOCALAPPDATA\${APP}\*.*" 0 done
        MessageBox MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2 "$(AskUserFiles)" /SD IDNO IDNO done
        RMDir /r "$LOCALAPPDATA\${APP}"
    done:
SectionEnd
