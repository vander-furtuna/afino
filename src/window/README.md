# Janela do Afino

**Em andamento.** Tem o menu lateral, os presets, os dispositivos, as configurações, o modo avançado, que edita os filtros, o modo Faixas, com 10 controles verticais, e o modo simples: curva, graves, médios, agudos, força, comparação e presets, inclusive os que a pessoa salva. O instalador a leva, e ela abre pela bandeja.

| Arquivo | O que faz |
| --- | --- |
| `window.xaml` | O desenho da tela |
| `window.cpp` | Abre a janela, desenha as prévias e conversa com a bandeja |
| `src/application/preset_groups.h` | Os grupos e a prévia dos presets, iguais na janela e na bandeja |
| `src/core/library.h` | Os presets da pessoa e o texto em que são guardados |
| `src/application/simple_mode.h` | O que a tela diz sobre o som |
| `src/application/band_editor.h` | As regras do modo avançado: números, filtros e desfazer |
| `src/application/ten_bands.h` | As 10 faixas fixas, e como elas se aproximam de um som |
| `src/core/draft.h` | Os filtros alterados e ainda não salvos, e o texto em que são guardados |
| `src/application/preset_details.h` | A origem e a explicação de cada preset |
| `src/application/devices.h` | As saídas com o motor e o que a tela diz de cada uma |
| `src/application/window_messages.h` | O que a janela e a bandeja dizem uma à outra |

Cada tela é montada na primeira vez que a pessoa a abre e depois fica guardada. Descartar ao sair gastou mais memória, como mostram os [testes](../../docs/11-tests-and-results.md).

A bandeja continua sendo a única a falar com o motor: a janela pede, e ela decide. O motivo está na decisão [0007](../../docs/adr/0007-tray-owns-the-settings.md).

Depois de compilar, abra `build/dev/bin/janela/afino-janela.exe`. Tudo o que ela precisa está na mesma pasta, pelo motivo da decisão [0008](../../docs/adr/0008-window-carries-its-runtime.md).

O motivo de ser em C++ está na decisão [0006](../../docs/adr/0006-window-in-cpp.md).
