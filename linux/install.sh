#!/bin/sh
# Tenger képernyőkímélő – telepítő (felhasználói szintű, rendszergazda nem kell)
set -e
cd "$(dirname "$0")"

BIN_DIR="$HOME/.local/bin"
mkdir -p "$BIN_DIR"

# 1) Program: a mellékelt binárist használja; ha nem fut ezen a gépen, lefordítja.
if ./tenger --help >/dev/null 2>&1; then
    cp tenger "$BIN_DIR/tenger"
else
    echo "A mellékelt program nem fut ezen a gépen, lefordítom..."
    echo "(Ehhez kell: gcc, libx11-dev, libgl-dev – Ubuntun: sudo apt install gcc libx11-dev libgl-dev)"
    gcc -O2 -o "$BIN_DIR/tenger" tenger_linux.c -lX11 -lGL -lm
fi
chmod +x "$BIN_DIR/tenger"
echo "Telepítve: $BIN_DIR/tenger"

# 2) XScreenSaver: felveszi a programlistára
XS="$HOME/.xscreensaver"
if [ -f "$XS" ]; then
    if grep -q "tenger -root" "$XS"; then
        echo "Az XScreenSaver listáján már szerepel."
    else
        cp "$XS" "$XS.mentes"
        # a "programs:" sor utáni első helyre szúrja be
        awk -v bin="$BIN_DIR/tenger" '
            { print }
            /^programs:/ && !done { print "  \"Tenger\"  GL: " bin " -root\t\t\t\t    \\n\\"; done=1 }
        ' "$XS.mentes" > "$XS"
        echo "Felvettem az XScreenSaver listájára (biztonsági mentés: $XS.mentes)."
        echo "Nyisd meg az xscreensaver-settings programot, és válaszd a „Tenger” elemet."
    fi
else
    echo
    echo "Nem találtam ~/.xscreensaver fájlt."
    echo "Ha XScreenSavert használsz: indítsd el egyszer az xscreensaver-settings programot,"
    echo "zárd be, majd futtasd újra ezt a telepítőt."
fi

echo
echo "Kipróbálás most:  tenger            (teljes képernyő, bármilyen gombra kilép)"
echo "                  tenger --window   (ablakban, Esc-re kilép)"
