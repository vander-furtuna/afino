# Continuação

Este arquivo é o ponto de partida do Claude Code local. Estado em 28/12/2026.

## De onde partir

- **Branch:** `claude/bandeja-e-instalador`. Ela sai da `main`, que já tem o motor (PR 1, com merge feito por Vander), e acrescenta o código em andamento e esta pasta.
- **Não há pull request aberto.** A etapa 3 está pela metade.
- **O merge é sempre de Vander.** Compilação automática no GitHub, só com o sim dele.

```sh
git fetch origin
git switch claude/bandeja-e-instalador
```

## Estado de cada parte

| Parte | Onde | Situação |
| --- | --- | --- |
| Motor | `motor/src/motor.cpp`, `filtros.h`, `ajuste.h`, `presets.h` | Pronto. Versão 4, com sinal de vida. A versão 3 é a que rodou no Windows |
| Ferramenta de teste | `motor/src/afino.cpp` | Pronta. O executável passou a se chamar `afino-teste.exe`, porque `afino.exe` agora é a bandeja |
| Código que mexe no Windows | `motor/src/sistema.h` | Saiu da ferramenta de teste para ser usado também pelo instalador. Os testes simulados passam |
| Bandeja | `app/src/bandeja.cpp`, `visual.h`, `preferencias.h` | Escrita. Painel visto só no Wine. Menu, atalho, ícone e início com o Windows sem teste |
| Instalador | `app/src/instalador.cpp` | Escrito. Uma passada no Wine, com falha na desinstalação |
| Janela em WinUI 3 | Não existe | Só modelada |

## Problemas conhecidos

1. **A desinstalação falhou no Wine.** Mensagem: "Não consegui soltar o motor de todas as saídas". Aconteceu numa saída que não tinha a chave `FxProperties`, criada pelo Afino. A suspeita é a remoção da chave vazia, em `detachAll` e `deleteOpenKey`, que usa `NtDeleteKey`. Pode ser só do Wine, mas **esse caminho nunca rodou no Windows**: os fones Realtek já tinham a chave. As saídas Epson e NVIDIA do PC de Vander podem cair nele.
2. **Falha com código de sucesso.** Com `/silencioso`, se o app já está instalado e a nova saída é recusada, o instalador termina com 0. `start` olha só `ok`, e não `failed`.
3. **Falta avisar sobre o Equalizer APO** antes de instalar.
4. **O painel não fala com leitor de tela.** O menu do botão direito, que é nativo, cobre as mesmas ações.
5. **O atalho tem três opções fixas,** e Ctrl + Alt + E pode tomar o AltGr + E do teclado.
6. **O efeito ainda se chama "Afino (teste)"** no registro, em `motor/src/apo.h`.
7. **A versão está escrita em mais de um lugar:** `recursos.h`, os manifestos, `motor.cpp` e `registerEffect`, em `sistema.h`.
8. **Força, tom e presets da pessoa** não chegam à bandeja.

## Compilar

Precisa de Python e do pacote `ziglang`, que traz o compilador:

```sh
python3 -m pip install ziglang numpy scipy
motor/compilar.sh    # motor/bin/motor.dll e motor/bin/afino-teste.exe
app/compilar.sh      # app/bin/Instalar Afino.exe, com tudo dentro
```

Os scripts são `sh` e só rodaram no Linux. No Windows, use o Git Bash e confira se `python3` existe, porque às vezes o comando se chama `python`. A outra saída é levar o projeto para o Visual Studio, que a janela em WinUI 3 pede de qualquer forma. O código não usa nada próprio do Zig.

## Testar

```sh
python3 motor/testes/som.py        # filtros, presets, limitador e trocas
python3 motor/testes/registro.py   # instalar, reparar e remover num registro simulado
```

`registro.py` recorta trechos de `sistema.h` pelo texto que os cerca. Se mudar o nome ou a ordem das funções, ajuste os marcadores.

Depois de compilar, no Windows, `.\motor\bin\afino-teste testar` confere a DLL sem instalar nada.

`app/bin/simulado.exe` mexe de verdade no registro e nos arquivos, e só finge o serviço de som. Use em máquina virtual ou no Wine, nunca no PC do dia a dia. A variável `AFINO_FALHA=N` faz as N primeiras etapas serem recusadas.

## Cuidados no PC de Vander

- **Equalizer APO 1.4.2 instalado.** Não mexa nele nem nas chaves dele.
- **`DisableProtectedAudioDG` já estava em 1** antes do Afino. O desinstalador deve deixá-la em 1.
- **`{00123682-6AD4-4737-98CC-6092E12453CC},0` muda sozinha** nos fones. Não é resto do Afino.
- **A saída padrão são os fones Realtek,** número 4 no `listar`.
- **Instalar e remover param o som** por alguns segundos. Combine o momento, crie um ponto de restauração antes do primeiro teste do instalador e comece com volume baixo.
- **Teste e app não convivem.** Rode `afino-teste remover` antes de instalar o app.

## Se o som parar

1. Desinstale pelo Windows, ou rode `afino-teste remover`, conforme o que estiver instalado, num Terminal como administrador.
2. Se o som não voltar, reinicie o computador e repita.
3. Se ainda não voltar, use o ponto de restauração.

Não apague `HKLM\SOFTWARE\Afino` nem `HKLM\SOFTWARE\AfinoTeste` à mão: é ali que está o caminho de volta.

## Próximos passos

**Primeiro, o motor**

1. Ouvir os presets com música: `afino-teste instalar 4` e depois `afino-teste ouvir`. Compare Grave reforçado, Voz clara, Sala hi-fi 1974 e Volume baixo. Se houver estalo, o lugar é `Engine::mixChange`, em `filtros.h`.

**Depois, fechar a etapa 3**

2. Conversar com Vander sobre as perguntas 1 a 5 de [13-a-modelar.md](13-a-modelar.md).
3. Corrigir os problemas 1, 2 e 3 acima.
4. Testar o instalador nos fones: foto, instalar, usar, desinstalar, foto, comparar.
5. Testar a bandeja: ligar, trocar, comparar, atalho, sair, encerrar pelo Gerenciador de Tarefas (o som original volta em até 6 s), iniciar com o Windows, tema claro e escuro, outra cor de destaque, escala da tela em 125% e 150%.
6. Medir a memória da bandeja. A meta é 10 MB.
7. Repetir numa saída sem efeitos do fabricante, como a da NVIDIA.
8. Abrir o pull request da etapa 3.

**Em seguida**

9. Etapa 4: escolher a linguagem da janela, montar o projeto WinUI 3, fazer o modo simples e os presets, e ouvir os 17.
10. Etapa 5: modo avançado, importar e exportar.
11. Etapa 6: outros computadores, placas de som e jogos.

## Convenções do código

- Comentários em inglês, em minúsculas e curtos. Textos para a pessoa, commits e pull requests em português.
- Cabeçalhos `ajuste.h`, `filtros.h` e `presets.h` não dependem do Windows, e devem continuar assim: os testes e a janela usam os mesmos.
- No caminho do som (`APOProcess` e `Engine::process`): sem alocar memória, sem trava, sem arquivo e sem registro.
- Nada de dados pessoais no código, nos commits ou nos testes.
