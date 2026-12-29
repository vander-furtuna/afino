# Janela do Afino

**Em andamento.** Por enquanto, só mostra os presets de fábrica. Não muda o som e não entra no instalador.

| Arquivo | O que faz |
| --- | --- |
| `window.xaml` | O desenho da tela |
| `window.cpp` | Abre a janela e preenche a lista |
| `src/application/preset_groups.h` | Os grupos em que os presets aparecem |

Depois de compilar, abra `build/dev/bin/afino-janela.exe`. Ela precisa do Windows App Runtime 2.5 ou mais novo e, se ele faltar, o Windows avisa.

O motivo de ser em C++ está na decisão [0006](../../docs/adr/0006-window-in-cpp.md).
