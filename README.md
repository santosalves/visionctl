# Vision Control

Controla a webcam HyperX (Vision S) no Linux: imagem, exposição, foco e
enquadramento (pan/tilt/zoom), com preview ao vivo, como o NGENUITY no
Windows. Os ajustes ficam salvos em um perfil persistente que pode ser
aplicado no login ou a qualquer momento pela linha de comando.

## Uso

- `visionctl` — abre a janela de controle
- `visionctl apply [--json]` — aplica o perfil salvo sem abrir janela
- `visionctl apply --device /dev/video2` — escolhe o dispositivo

O perfil fica em `~/.config/visionctl/profile.json`: cada movimento de
controle é salvo automaticamente. O interruptor **Custom settings** ativa ou
desativa os ajustes (desativado, a câmera volta aos padrões de fábrica, mas
o perfil é preservado). **Apply settings at login** cria uma entrada em
`~/.config/autostart` que roda `visionctl apply` a cada login.

## Atalhos

| Tecla | Ação |
| ----- | ---- |
| Space | Ativa/desativa os ajustes personalizados |
| P | Mostra/esconde o preview |
| R | Restaura os padrões de fábrica |
| ? | Mostra/esconde os atalhos |
| Q | Sai |

## Desenvolvimento

- `bin/build` — compila em `build/`
- `bin/test` — compila e roda os testes offscreen
- `cmake --install build --prefix ~/.local` — instala para o usuário (lançador de apps)

## Repositório

- Principal (Gitea): `gitea.lab.internal:santosalves/visionctl.git`
- Réplica (GitHub): https://github.com/santosalves/visionctl — espelhada
  automaticamente a cada push no Gitea (push mirror server-side)
