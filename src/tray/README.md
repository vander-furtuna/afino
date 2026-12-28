# Bandeja e instalador do Afino

**Em andamento.** Compila e abre no Wine. Nunca rodou num Windows, e há problemas conhecidos em [docs/12-continuation.md](../../docs/12-continuation.md). Não use no dia a dia ainda.

| Arquivo | O que faz |
| --- | --- |
| `src/tray/tray.cpp` | Ícone, painel, menu, atalho, início com o Windows e sinal de vida para o motor |
| `src/tray/visual.h` | Tema, cor de destaque, fontes e desenho do ícone |
| `src/core/preferences.h` | O que a pessoa escolheu e o texto em que isso é guardado |
| `src/installer/installer.cpp` | Instala, repara, muda as saídas e desinstala |

Para compilar e testar, veja o [CONTRIBUTING.md](../../CONTRIBUTING.md).
