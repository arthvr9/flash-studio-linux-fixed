# Flash Studio no Arch Linux

Correções para rodar o Flash Studio 1.7.8 (AppImage do Ubuntu 24.04) no Arch.
O programa não está incluído: baixe o arquivo no site da FlashForge.

## Instalar

```bash
sudo pacman -S --needed webkit2gtk-4.1 patch
./install.sh Flash_Studio_ubuntu24.04_V1.7.8-.zip
```

Instala em `~/.local/opt/flash-studio` e cria o atalho no menu.
Para usar outra pasta, passe o caminho como segundo argumento.

## O que o patch corrige

O assistente inicial (Setup Wizard) travava por dois motivos:

1. **"Loading" infinito.** `window.open(..., '_self')` não navega dentro do
   programa. Trocado por `window.location.href`.
2. **Lista de impressoras vazia.** As páginas só enviam mensagens se o user agent
   contiver `BBL-Slicer`, mas o programa usa `Orca-Flashforge`. Agora aceitam os dois.

## Limitações

- Testado só com a versão 1.7.8, no XFCE com X11.
- Só o assistente foi testado. Fatiamento e conexão com a impressora, não.
- A checagem de `BBL-Slicer` também existe em `login`, `homepage`, `orca` e
  `include`, dentro de `resources/web`. O patch não altera essas pastas.
