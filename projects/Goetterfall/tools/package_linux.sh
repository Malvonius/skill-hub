#!/bin/bash
# Builds build/Goetterfall-linux.tar.gz: game binary (pck embedded), icon and an installer
# that adds a menu entry (Linux Mint 21+ / any distro with glibc 2.34+).
# Needs: godot 4.8 in PATH (or GODOT=...) and the 4.8 export templates.
set -euo pipefail
cd "$(dirname "$0")/.."
GODOT=${GODOT:-godot}
OUT=build/linux
mkdir -p "$OUT"
"$GODOT" --headless --path . --export-release Linux "$OUT/Goetterfall.x86_64"
cp art/sigrun.png "$OUT/goetterfall.png"
cat > "$OUT/install.sh" <<'EOS'
#!/bin/bash
# Installs Götterfall for this user and adds it to the menu.
set -euo pipefail
SRC="$(cd "$(dirname "$0")" && pwd)"
DEST="$HOME/.local/share/goetterfall"
mkdir -p "$DEST" "$HOME/.local/share/applications"
cp "$SRC/Goetterfall.x86_64" "$SRC/goetterfall.png" "$DEST/"
chmod +x "$DEST/Goetterfall.x86_64"
cat > "$HOME/.local/share/applications/goetterfall.desktop" <<EOD
[Desktop Entry]
Type=Application
Name=Götterfall
Exec="$DEST/Goetterfall.x86_64"
Icon=$DEST/goetterfall.png
Categories=Game;
Terminal=false
EOD
echo "Götterfall installiert. Im Menü unter Spiele."
EOS
chmod +x "$OUT/install.sh" "$OUT/Goetterfall.x86_64"
tar -czf build/Goetterfall-linux.tar.gz -C build linux
ls -lh build/Goetterfall-linux.tar.gz
