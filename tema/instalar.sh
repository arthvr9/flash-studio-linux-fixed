#!/usr/bin/env bash
# Instala o tema escuro monocromático. Não altera o executável.
# Uso: tema/instalar.sh [pasta do Flash Studio]     (--remover para desfazer)
set -euo pipefail
here=$(dirname "$(readlink -f "$0")")
remover=0; [ "${1:-}" = --remover ] && { remover=1; shift; }
app=$(readlink -f "${1:-$HOME/.local/opt/flash-studio}")
desk=${XDG_DATA_HOME:-$HOME/.local/share}/applications/flash-studio.desktop
[ -x "$app/bin/flash studio" ] || { echo "Flash Studio não encontrado em $app" >&2; exit 1; }

if [ $remover = 1 ]; then
    [ ! -f "$desk" ] || sed -i "s#^Exec=.*#Exec=\"$app/AppRun\" %F#" "$desk"
    rm -f "$app/flash-studio-tema" "$app/bin/tema.so"
    echo "Tema removido."; exit 0
fi

for c in gcc nm python3; do
    command -v $c >/dev/null || { echo "Falta: sudo pacman -S --needed gcc binutils python" >&2; exit 1; }
done
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
python3 "$here/gerar.py" "$app/bin/flash studio" "$tmp/enderecos.h"
gcc -shared -fPIC -O2 -Wall -I"$tmp" -o "$tmp/tema.so" "$here/tema.c" -ldl
install -m755 "$tmp/tema.so" "$app/bin/tema.so"
cat > "$tmp/abrir" <<'EOF'
#!/bin/bash
# Abre o Flash Studio com o tema. Para abrir sem ele, use o AppRun.
dir=$(dirname "$(readlink -f "$0")")
export GTK_THEME=${GTK_THEME:-Adwaita:dark}
export LD_PRELOAD="$dir/bin/tema.so${LD_PRELOAD:+:$LD_PRELOAD}"
exec "$dir/AppRun" "$@"
EOF
install -m755 "$tmp/abrir" "$app/flash-studio-tema"
[ ! -f "$desk" ] || sed -i "s#^Exec=.*#Exec=\"$app/flash-studio-tema\" %F#" "$desk"
echo "Tema instalado. Abra pelo menu ou por: $app/flash-studio-tema"
