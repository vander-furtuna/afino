# Continuação

Este arquivo é o ponto de partida do Claude Code local. Estado em 28/12/2026.

## De onde partir

- **Branch:** `feature/project-standards`. Ela sai de `claude/bandeja-e-instalador`, que tem o código em andamento da etapa 3, e reorganiza o projeto.
- **Nada disso está na `main` ainda.** O pull request vai para `develop` e leva junto o código da etapa 3, que está pela metade.
- **O merge é sempre de Vander.** O projeto segue o Git Flow do [CONTRIBUTING.md](../CONTRIBUTING.md).

## Estado de cada parte

| Parte | Onde | Situação |
| --- | --- | --- |
| Motor | `src/engine/engine.cpp` e `src/core` | Pronto. Versão 4, com sinal de vida. A versão 3 é a que rodou no Windows |
| Ferramenta de teste | `src/cli/cli.cpp` | Pronta. O executável se chama `afino-teste.exe`, porque `afino.exe` é a bandeja |
| Casos de uso | `src/application` | Ligar o motor à saída, soltar e desfazer, e a chave da proteção. Saíram de `src/windows/system.h` sem mudar o que fazem |
| Bandeja | `src/tray` | Escrita. Painel visto só no Wine. Menu, atalho, ícone e início com o Windows sem teste |
| Instalador | `src/installer/installer.cpp` | Escrito. Uma passada no Wine, com falha na desinstalação |
| Janela em WinUI 3 | Não existe | Só modelada |

## Problemas conhecidos

1. **A desinstalação falhou no Wine.** Mensagem: "Não consegui soltar o motor de todas as saídas", numa saída sem a chave `FxProperties`. A causa provável é a permissão de apagar, que o código não pedia: no Windows, o modo de backup a concede sozinho, e o Wine pode ignorar esse modo. O código agora pede a permissão. **Falta confirmar no Wine e com o instalador no Windows.** Um teste cobre esse caminho no registro do usuário, sem o modo de backup. As saídas do PC de Vander já têm a chave, inclusive Epson e NVIDIA, então testar nelas não passa por ele.
2. **Falha com código de sucesso.** Com `/silencioso`, se o app já está instalado e a nova saída é recusada, o instalador termina com 0. `start` olha só `ok`, e não `failed`.
3. **Falta avisar sobre o Equalizer APO** antes de instalar.
4. **O painel não fala com leitor de tela.** O menu do botão direito, que é nativo, cobre as mesmas ações.
5. **O atalho tem três opções fixas,** e Ctrl + Alt + E pode tomar o AltGr + E do teclado.
6. **O efeito ainda se chama "Afino (teste)"** no registro, em `src/windows/apo.h`.
7. **Resolvido:** a versão agora só é escrita em `CMakeLists.txt`.
8. **Força, tom e presets da pessoa** não chegam à bandeja.

## Compilar e testar

```powershell
./scripts/build.ps1                   # compila e testa
./scripts/build.ps1 -Preset asan      # com AddressSanitizer
./scripts/build.ps1 -Preset release   # a entrega
```

Os detalhes estão no [CONTRIBUTING.md](../CONTRIBUTING.md). Nenhum desses comandos instala nada ou mexe no som.

O alvo `installer_simulated` gera `simulado.exe`, que mexe de verdade no registro e nos arquivos, e só finge o serviço de som. Use em máquina virtual, nunca no PC do dia a dia. A variável `AFINO_FAIL_STAGES=N` faz as N primeiras etapas serem recusadas.

**A DLL agora é compilada com o MSVC.** A que rodou no PC de Vander foi feita com o Zig, então repita a escuta com a nova.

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

1. Ouvir os presets com música: `afino-teste instalar 4` e depois `afino-teste ouvir`. Compare Grave reforçado, Voz clara, Sala hi-fi 1974 e Volume baixo. Se houver estalo, o lugar é `Engine::mixChange`, em `src/core/filters.h`.

**Depois, fechar a etapa 3**

2. Conversar com Vander sobre as perguntas 1 a 5 de [13-open-questions.md](13-open-questions.md).
3. Corrigir os problemas 1, 2 e 3 acima.
4. Testar o instalador nos fones: foto, instalar, usar, desinstalar, foto, comparar.
5. Testar a bandeja: ligar, trocar, comparar, atalho, sair, encerrar pelo Gerenciador de Tarefas (o som original volta em até 6 s), iniciar com o Windows, tema claro e escuro, outra cor de destaque, escala da tela em 125% e 150%.
6. Medir a memória da bandeja. A meta é 10 MB.
7. Repetir numa saída sem efeitos do fabricante, como a da NVIDIA.
8. Abrir o pull request com o que faltar da etapa 3 para `develop`.

**Em seguida**

9. Etapa 4: escolher a linguagem da janela, montar o projeto WinUI 3, fazer o modo simples e os presets, e ouvir os 17.
10. Etapa 5: modo avançado, importar e exportar.
11. Etapa 6: outros computadores, placas de som e jogos.

## Convenções

Estão no [CONTRIBUTING.md](../CONTRIBUTING.md): idioma, arquitetura, testes, Git Flow e commits. As decisões e os motivos estão em [adr](adr/README.md).

- Comentários do código em minúsculas e curtos.
- Nada de dados pessoais no código, nos commits ou nos testes.
