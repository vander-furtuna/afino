# Bandeja e instalador do Afino

**Em andamento.** Compila e abre no Wine. Nunca rodou num Windows, e há problemas conhecidos em [docs/12-continuacao.md](../docs/12-continuacao.md). Não use no dia a dia ainda.

| Arquivo | O que faz |
| --- | --- |
| `src/bandeja.cpp` | Ícone, painel, menu, atalho, início com o Windows e sinal de vida para o motor |
| `src/visual.h` | Tema, cor de destaque, fontes e desenho do ícone |
| `src/preferencias.h` | O que a pessoa escolheu, guardado na pasta dela |
| `src/instalador.cpp` | Instala, repara, muda as saídas e desinstala |
| `src/*.rc`, `*.manifest`, `recursos.h` | Ícone, versão, permissões e arquivos embutidos |

```sh
./compilar.sh           # gera bin/Instalar Afino.exe
./compilar.sh simulado  # gera bin/simulado.exe, que finge o serviço de som. Só para testes
```

Os dois comandos precisam de Python com o pacote `ziglang`.
