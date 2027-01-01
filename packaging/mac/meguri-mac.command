#!/bin/bash
# PetitPlanet Meguri - chay tren macOS qua yaagl (Wine + DXMT).
# Double-click file nay trong Finder (hoac: chmod +x + ./meguri-mac.command).
# Che do: ATTACH vao game Petit Planet dang chay san trong prefix cua yaagl.
set -u

cd "$(dirname "$0")" || exit 1
HERE="$(pwd)"

say() { printf '%s\n' "$*"; }
die() { printf '\n[LOI] %s\n' "$*"; printf 'Nhan phim bat ky de dong...'; read -n 1 -s -r; printf '\n'; exit 1; }

# --- yaagl directory -------------------------------------------------------
YAAGL_DIR="${MEGURI_YAAGL_DIR:-$HOME/Library/Application Support/Yaagl PP OS}"
# yaagl uses wine64 when present, otherwise the wine loader (older/custom builds).
WINE=""
for loader in "$YAAGL_DIR/wine/bin/wine64" "$YAAGL_DIR/wine/bin/wine"; do
    if [ -x "$loader" ] || [ -f "$loader" ]; then WINE="$loader"; break; fi
done
[ -n "$WINE" ] || die "Khong tim thay wine cua yaagl tai:
  $YAAGL_DIR/wine/bin/wine64
  $YAAGL_DIR/wine/bin/wine
Neu yaagl cua ban cai o ten khac, chay lai bang:
  MEGURI_YAAGL_DIR=\"/duong/dan/Yaagl XXX\" ./meguri-mac.command"

# --- wineprefix ------------------------------------------------------------
WINEPREFIX="${MEGURI_WINEPREFIX:-$YAAGL_DIR/wineprefix}"
if [ ! -d "$WINEPREFIX" ]; then
    for candidate in "$YAAGL_DIR"/*/wineprefix "$YAAGL_DIR"/wineprefix*; do
        if [ -d "$candidate" ]; then WINEPREFIX="$candidate"; break; fi
    done
fi
[ -d "$WINEPREFIX" ] || die "Khong tim thay wineprefix cua yaagl (mong doi: $YAAGL_DIR/wineprefix).
Chay game bang yaagl mot lan de yaagl tao prefix, roi thu lai."

# --- game directory --------------------------------------------------------
GAME_DIR="${MEGURI_GAME_DIR:-}"
if [ -z "$GAME_DIR" ]; then
    # yaagl: <yaaglDir>/Users/<macuser>/Petit Planet/PetitPlanet.exe.
    # Some installs keep the game under the macOS user folder instead
    # (~/Petit Planet), so try that too before giving up.
    for base in "$YAAGL_DIR" "$HOME"; do
        for candidate in "$base"/Users/*/"Petit Planet" "$base"/"Petit Planet"; do
            if [ -f "$candidate/PetitPlanet.exe" ]; then GAME_DIR="$candidate"; fi
        done
        [ -z "$GAME_DIR" ] || break
    done
fi
[ -n "$GAME_DIR" ] || die "Khong tim thay thu muc game 'Petit Planet' trong:
  $YAAGL_DIR/Users/*/Petit Planet
  ~/Petit Planet
Cai game trong yaagl truoc, hoac chay lai voi:
  MEGURI_GAME_DIR=\"/duong/dan/Petit Planet\" ./meguri-mac.command"
[ -f "$GAME_DIR/PetitPlanet.exe" ] || die "Khong thay PetitPlanet.exe trong: $GAME_DIR"

# --- GMStart.exe -----------------------------------------------------------
EXE_DIR="$HERE"
[ -f "$EXE_DIR/GMStart.exe" ] || EXE_DIR="$HERE/.."
[ -f "$EXE_DIR/GMStart.exe" ] || die "Khong thay GMStart.exe (dat no canh file .command nay hoac o thu muc cha)."

# --- game phai dang chay (che do attach) -----------------------------------
if ! pgrep -if PetitPlanet >/dev/null 2>&1; then
    if [ "${MEGURI_FORCE:-0}" != "1" ]; then
        die "Game Petit Planet chua chay.
1. Mo game bang yaagl, vao den man hinh choi (trong the gioi).
2. Chay lai file nay.
(Nang cao: MEGURI_FORCE=1 de GMStart tu khoi dong game - khong khuyen dung vi thieu env DXMT cua yaagl.)"
    fi
fi

# --- env giong yaagl -------------------------------------------------------
WINEPREFIX="$WINEPREFIX" ; export WINEPREFIX
export WINEMSYNC=1
export DXMT_ENABLE_NVEXT=1
export DXMT_LOG_PATH="$YAAGL_DIR"
export DXMT_CONFIG_FILE="$YAAGL_DIR/dxmt.conf"
export WINEDLLOVERRIDES=""

# --- duong dan Windows (Z:\...) -------------------------------------------
GAME_WIN="Z:$(printf '%s' "$GAME_DIR" | tr '/' '\\')\\PetitPlanet.exe"

say "yaagl      : $YAAGL_DIR"
say "wine       : $WINE"
say "wineprefix : $WINEPREFIX"
say "game       : $GAME_DIR"
say "GMStart    : $EXE_DIR/GMStart.exe"
say ""

cd "$EXE_DIR" || die "Khong cd duoc vao $EXE_DIR"

if [ "${MEGURI_DRY_RUN:-0}" = "1" ]; then
    say "[DRY-RUN] lenh se chay:"
    say "  WINEPREFIX=$WINEPREFIX WINEMSYNC=1 DXMT_ENABLE_NVEXT=1 \"$WINE\" \"$EXE_DIR/GMStart.exe\" \"$GAME_WIN\""
    exit 0
fi

say "Dang inject vao game dang chay..."
"$WINE" "$EXE_DIR/GMStart.exe" "$GAME_WIN"
STATUS=$?

say ""
if [ $STATUS -eq 0 ]; then
    say "Xong. Bam phim Insert trong cua so game de hien / an panel Meguri."
else
    say "GMStart tra ve ma loi $STATUS. Xem thong bao phia tren."
    say "Neu game vua cap nhat: tool co the khong tuong thich ban game moi (can ban build moi)."
fi
printf 'Nhan phim bat ky de dong...'; read -n 1 -s -r; printf '\n'
exit "$STATUS"
