#!/bin/sh
# Selenographia — desinstalar.
#
# Borra todo lo que instaló «make install»: el programa, sus datos (mapas, nomenclatura, fuentes, temas),
# las traducciones, la entrada del menú, los íconos y la documentación. Después pregunta si borrar también
# los datos del usuario: observaciones, instrumentos y preferencias.
#
#   sh uninstall.sh                     busca dónde está instalado (o /usr/local) y pregunta todo
#   sudo sh uninstall.sh                si se instaló con sudo
#   sh uninstall.sh --prefix /usr       otro PREFIX
#   sh uninstall.sh --dry-run           solo muestra lo que borraría
#   sh uninstall.sh --yes               sin preguntar; conserva los datos del usuario
#   sh uninstall.sh --yes --purge       sin preguntar; borra también los datos del usuario
#
# También queda instalado en PREFIX/share/selenographia/uninstall.sh, para usarlo sin la carpeta del código.
# Copyright (C) 2026 Santiago Roland, Sculptor Astro Soft. GPL v3 o posterior.

APP=selenographia
PREFIX=
YES=0
PURGE=ask
DRY=0

while [ $# -gt 0 ]; do
    case "$1" in
        --prefix) PREFIX=$2; shift ;;
        --prefix=*) PREFIX=${1#--prefix=} ;;
        --yes|-y) YES=1 ;;
        --purge) PURGE=yes ;;
        --keep-data) PURGE=no ;;
        --dry-run|-n) DRY=1 ;;
        --help|-h) sed -n '2,16p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) echo "Opción desconocida: $1 (ver --help)" >&2; exit 2 ;;
    esac
    shift
done

# --- dónde está instalado ---------------------------------------------------------------------
if [ -z "$PREFIX" ]; then
    here=$(cd "$(dirname "$0")" 2>/dev/null && pwd)
    case "$here" in
        */share/$APP) PREFIX=${here%/share/"$APP"} ;;     # el uninstall.sh instalado
    esac
fi
if [ -z "$PREFIX" ]; then
    bin=$(command -v $APP 2>/dev/null)
    case "$bin" in
        */bin/$APP) PREFIX=${bin%/bin/"$APP"} ;;
        *) PREFIX=/usr/local ;;
    esac
fi
SHARE=$PREFIX/share

# --- lo instalado ------------------------------------------------------------------------------
FILES=
add() { [ -e "$1" ] && FILES="$FILES
$1"; }
add "$PREFIX/bin/$APP"
add "$SHARE/$APP"
add "$SHARE/applications/$APP.desktop"
add "$SHARE/doc/$APP"
for mo in "$SHARE"/locale/*/LC_MESSAGES/"$APP".mo; do add "$mo"; done
for ic in "$SHARE"/icons/hicolor/*/apps/"$APP".png "$SHARE"/icons/hicolor/scalable/apps/"$APP".svg; do add "$ic"; done

# --- los datos del usuario ---------------------------------------------------------------------
# Con sudo, el usuario es el que llamó a sudo, no root.
if [ "$(id -u)" = 0 ] && [ -n "${SUDO_USER:-}" ]; then
    UHOME=$(getent passwd "$SUDO_USER" 2>/dev/null | cut -d: -f6)
    [ -n "$UHOME" ] || UHOME=$(eval echo "~$SUDO_USER")
    UCONF=$UHOME/.config
    UDATA=$UHOME/.local/share
    UOWNER=$SUDO_USER
else
    UHOME=$HOME
    UCONF=${XDG_CONFIG_HOME:-$HOME/.config}
    UDATA=${XDG_DATA_HOME:-$HOME/.local/share}
    UOWNER=$(id -un)
fi
CONFDIR=$UCONF/$APP
DATADIR=${SELENOGRAPHIA_DATA:-$UDATA/$APP}

echo "Selenographia — desinstalar"
echo
if [ -z "$FILES" ]; then
    echo "No hay nada de Selenographia instalado en $PREFIX."
    echo "Si se instaló en otro lugar: sh uninstall.sh --prefix /usr"
else
    echo "Instalado en $PREFIX; se borra:"
    echo "$FILES" | sed '/^$/d; s/^/  /'
fi

# Permisos: hace falta poder escribir donde está cada cosa.
if [ -n "$FILES" ] && [ $DRY = 0 ]; then
    nowrite=
    while IFS= read -r f; do
        [ -n "$f" ] && [ ! -w "$(dirname "$f")" ] && nowrite=$(dirname "$f")
    done <<EOF
$FILES
EOF
    if [ -n "$nowrite" ]; then
        echo
        echo "No hay permiso para borrar en $nowrite. Probá con:  sudo sh $0 --prefix $PREFIX"
        exit 1
    fi
fi

ask() {   # ask "pregunta"  → 0 si contesta que sí
    printf '%s [s/N] ' "$1"
    read -r ans || ans=
    case "$ans" in s|S|si|sí|Si|Sí|SI|y|Y|yes) return 0 ;; *) return 1 ;; esac
}

if [ -n "$FILES" ] && [ $DRY = 0 ] && [ $YES = 0 ]; then
    echo
    ask "¿Borrar Selenographia de $PREFIX?" || { echo "No se borró nada."; exit 0; }
fi

if [ -n "$FILES" ]; then
    if [ $DRY = 1 ]; then
        echo "(--dry-run: no se borró nada)"
    else
        while IFS= read -r f; do [ -n "$f" ] && rm -rf "$f"; done <<EOF
$FILES
EOF
        # La caché de íconos, al día (como en make install).
        if [ -f "$SHARE/icons/hicolor/index.theme" ] || [ -f "$SHARE/icons/hicolor/icon-theme.cache" ]; then
            gtk-update-icon-cache -q -f -t "$SHARE/icons/hicolor" 2>/dev/null || true
        fi
        echo "Selenographia se borró de $PREFIX."
    fi
fi

# --- ¿y los datos del usuario? -----------------------------------------------------------------
echo
if [ ! -e "$CONFDIR" ] && [ ! -e "$DATADIR" ]; then
    echo "No hay datos de usuario de Selenographia (de $UOWNER)."
    exit 0
fi
echo "Datos del usuario ($UOWNER):"
[ -e "$CONFDIR" ] && echo "  $CONFDIR   preferencias"
if [ -e "$DATADIR" ]; then
    nobs=0
    [ -d "$DATADIR/observations" ] && nobs=$(find "$DATADIR/observations" -mindepth 1 -maxdepth 1 -type d | wc -l | tr -d ' ')
    size=$(du -sh "$DATADIR" 2>/dev/null | awk '{print $1}')
    if [ "$nobs" = 1 ]; then what="1 observación"; else what="$nobs observaciones"; fi
    echo "  $DATADIR   $what e instrumentos, $size"
fi
echo "Las imágenes y dibujos originales no están ahí y no se tocan: las fichas guardan solo su ruta."
echo "$UCONF/sculptor-astro-soft/ (idioma y perfil del observador) es de toda la suite y se conserva."

if [ $DRY = 1 ]; then
    echo "(--dry-run: no se borró nada)"
    exit 0
fi
case $PURGE in
    yes) del=1 ;;
    no) del=0 ;;
    *)
        if [ $YES = 1 ]; then del=0
        elif ask "¿Borrar también estos datos? No se puede deshacer."; then del=1
        else del=0
        fi ;;
esac
if [ $del = 1 ]; then
    rm -rf "$CONFDIR" "$DATADIR"
    echo "Datos del usuario borrados."
else
    echo "Los datos del usuario se conservan."
fi
