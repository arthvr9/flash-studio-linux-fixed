#!/usr/bin/env bash
# Instala o Flash Studio (AppImage do Ubuntu) no Arch, com o assistente corrigido.
# Uso: ./install.sh <arquivo .zip ou .AppImage> [pasta de destino]
set -euo pipefail

here=$(dirname "$(readlink -f "$0")")
data=${XDG_DATA_HOME:-$HOME/.local/share}
[ $# -ge 1 ] || { echo "Uso: $0 <arquivo .zip ou .AppImage> [destino]" >&2; exit 1; }
src=$(readlink -f "$1")
dest=$(readlink -m "${2:-$HOME/.local/opt/flash-studio}")

[ -f "$src" ] || { echo "Arquivo não encontrado: $1" >&2; exit 1; }
[ ! -e "$dest" ] || { echo "Destino já existe: $dest" >&2; exit 1; }
command -v patch >/dev/null || { echo "Falta: sudo pacman -S patch" >&2; exit 1; }
pacman -Q webkit2gtk-4.1 >/dev/null 2>&1 ||
    { echo "Falta: sudo pacman -S --needed webkit2gtk-4.1" >&2; exit 1; }

mkdir -p "$(dirname "$dest")"
tmp=$(mktemp -d "$(dirname "$dest")/.flash-studio.XXXXXX")
trap 'rm -rf "$tmp"' EXIT

case "$src" in
    *.zip) bsdtar -xf "$src" -C "$tmp"
           app=$(find "$tmp" -name '*.AppImage' -print -quit) ;;
    *)     cp "$src" "$tmp/app.AppImage"; app=$tmp/app.AppImage ;;
esac
[ -n "$app" ] || { echo "Nenhum AppImage dentro do zip" >&2; exit 1; }
chmod +x "$app"
(cd "$tmp" && "$app" --appimage-extract >/dev/null)

patch --binary -p1 -d "$tmp/squashfs-root" < "$here/patches/setup-wizard.patch"
mv "$tmp/squashfs-root" "$dest"

mkdir -p "$data/applications"
cat > "$data/applications/flash-studio.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Flash Studio
Comment=Fatiador 3D da FlashForge
Exec="$dest/AppRun" %F
Icon=$dest/resources/images/Orca-Flashforge_192px.png
Terminal=false
Categories=Graphics;3DGraphics;
MimeType=model/stl;model/3mf;application/vnd.ms-3mfdocument;application/prs.wavefront-obj;application/x-amf;
EOF
update-desktop-database "$data/applications" 2>/dev/null || true
echo "Instalado em $dest"
