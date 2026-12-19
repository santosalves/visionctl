# AGENTS.md — visionctl

Controle da webcam HyperX Vision S no Linux (C++ + Qt Quick, padrão dos apps Omarchy).

## Comandos

- `bin/build` — compila em `build/`
- `bin/test` — compila e roda a suíte offscreen (ctest); `-V` mostra cada teste
- `cmake --install build --prefix ~/.local` — instala para o usuário (lançador)
- `omarchy agent look app -- ./build/visionctl` — screenshot offscreen da janela

## Comportamento do app

- Perfil persistente em `~/.config/visionctl/profile.json` (`enabled`, `applyOnLogin`,
  `values` por chave v4l2 normalizada). Edições salvam com debounce de 400 ms.
- `enabled=false` restaura padrões de fábrica NA CÂMERA mas preserva os `values` do
  arquivo — não regrar isso no `save()`.
- Autostart: `~/.config/autostart/visionctl-apply.desktop` roda `visionctl apply`.
- CLI sem display: `visionctl apply [--json] [--device PATH]` (nunca instancia QGuiApplication).

## Armadilhas específicas

- A enumeração de controles usa `V4L2_CTRL_FLAG_NEXT_CTRL`; o ioctl já avança o `id` —
  não incrementar manualmente. Types filtrados: INTEGER/BOOLEAN/MENU (pula classes e read-only).
- G/S_EXT_CTRLS funciona para todos os controles (incluindo os da classe camera 0x009a*).
- Qt Multimedia abre o device com exclusividade: se o app (ou outro consumidor) está
  rodando, ffmpeg/v4l2 capture falha com "Device or resource busy". Controles (ioctls de
  controle) funcionam mesmo com o stream aberto por outro processo.
- No modelo da UI, mudanças só de `value` NÃO emitem `controlsChanged` — senão os
  delegates são recriados no meio do drag do slider.
- `Switch.toggled()` só dispara em interação do usuário; atalhos de teclado devem chamar
  o backend diretamente, não `toggle()`.
- O teste da janela usa `FakeCameraDevice` + `setPreviewEnabled(false)` para não abrir a
  câmera real no offscreen.
- Nomes crus do driver ("White Balance, Automatic") são normalizados para
  `white_balance_automatic` etc.; rótulos amigáveis ficam no QML (`controlLabel`).

## Perfil calibrado (dez/2026)

brightness=144, contrast=136, saturation=138, sharpness=120, backlight=0 (backlight_compensation
piora: escurece e adiciona ruído), WB auto, exposição auto, zoom=135, pan=0, tilt=-3600.
Calibrado com frames reais em /tmp/camtest; zoom 150+ fica apertado quando o usuário se inclina.

## Repositório

- Principal: Gitea `gitea.lab.internal:santosalves/visionctl.git` (remote `gitea`, upstream).
- Réplica: GitHub via push mirror server-side (não precisa push duplo).
