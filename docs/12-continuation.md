# Continuação

Este arquivo é o ponto de partida do Claude Code local. Estado em 01/01/2027.

## De onde partir

- **Branch:** `develop`, que já tem os padrões do projeto, a bandeja e o instalador. Crie a sua a partir dela.
- **As etapas 3, 4 e 5 terminaram** e estão na `main`, na versão `0.5.0-beta.1`.
- **O merge é sempre de Vander.** O projeto segue o Git Flow do [CONTRIBUTING.md](../CONTRIBUTING.md).

## Estado de cada parte

| Parte | Onde | Situação |
| --- | --- | --- |
| Motor | `src/engine/engine.cpp` e `src/core` | Pronto. Versão 5, com sinal de vida e medidores. Ouvida no Windows |
| Ferramenta de teste | `src/cli/cli.cpp` | Pronta. O executável se chama `afino-teste.exe`, porque `afino.exe` é a bandeja |
| Casos de uso | `src/application` | Ligar o motor à saída, soltar e desfazer, e a chave da proteção. Saíram de `src/windows/system.h` sem mudar o que fazem |
| Bandeja | `src/tray` | Pronta para a versão sem janela. Testada no PC de Vander, com início automático, temas, escalas e horas de uso |
| Instalador | `src/installer/installer.cpp` | Escrito. Instalou e desinstalou nos fones Realtek sem deixar restos. Os testes que faltavam foram verificados por Vander |
| Janela em WinUI 3 | `src/window` | Começada, em C++. Menu lateral, presets, dispositivos, configurações, modos Avançado, Faixas e Simples: curva, tom, força, comparação e presets, inclusive os da pessoa, pedindo à bandeja. Vai no instalador e abre pela bandeja |

## Problemas conhecidos

1. **A desinstalação falhou no Wine.** Mensagem: "Não consegui soltar o motor de todas as saídas", numa saída sem a chave `FxProperties`. A causa provável é a permissão de apagar, que o código não pedia: no Windows, o modo de backup a concede sozinho, e o Wine pode ignorar esse modo. O código agora pede a permissão. **Falta confirmar no Wine ou numa saída sem a chave:** o teste com o instalador foi nos fones, que já a tinham. Um teste cobre esse caminho no registro do usuário, sem o modo de backup. As saídas do PC de Vander já têm a chave, inclusive Epson e NVIDIA, então testar nelas não passa por ele.
2. **Resolvido:** com `/silencioso`, uma saída recusada agora faz o instalador terminar com 1, também na primeira instalação. O teste cobre a regra, e Vander verificou a recusa de verdade.
3. **Resolvido:** o instalador avisa sobre o Equalizer APO. O aviso foi visto no PC de Vander.
4. **O painel não fala com leitor de tela.** O menu do botão direito, que é nativo, cobre as mesmas ações.
5. **O atalho tem três opções fixas.** O padrão passou a ser Ctrl + Alt + F9, porque Ctrl + Alt + E toma o AltGr + E do teclado.
6. **O efeito ainda se chama "Afino (teste)"** no registro, em `src/windows/apo.h`.
7. **Resolvido:** a versão agora só é escrita em `CMakeLists.txt`.
8. **Resolvido:** fechar a bandeja com a música tocando deixava o motor surdo aos presets até o som recomeçar. O motor instalado antes de 29/12/2026 ainda tem o defeito, então atualize-o antes de testar presets. Confirmado com música no PC de Vander.
9. **Resolvido:** o motor não entrava num fone Bluetooth (JBL Tune 780NC, pelo driver "Smart Sound para áudio Bluetooth" da Intel). O driver aponta para efeitos da Realtek que o Windows não encontra, e o motor caía junto quando entrava na lista deles. Na gravação de 29/12/2026, fora da lista, ele processou som nas etapas da mistura e de cada programa. Na etapa final, não carregou nem sozinho. Na etapa de cada programa, continuou ativo depois de o fone reconectar e a lista voltar. O instalador escolheu a etapa da mistura. Confirmado com música no PC de Vander, também depois de reconectar o fone, reiniciar o computador e fazer uma chamada.

## Compilar e testar

```powershell
./scripts/build.ps1                   # compila e testa
./scripts/build.ps1 -Preset asan      # com AddressSanitizer
./scripts/build.ps1 -Preset release   # a entrega
```

Os detalhes estão no [CONTRIBUTING.md](../CONTRIBUTING.md). Nenhum desses comandos instala nada ou mexe no som.

O alvo `installer_simulated` gera `simulado.exe`, que mexe de verdade no registro e nos arquivos, e só finge o serviço de som. Use em máquina virtual, nunca no PC do dia a dia. A variável `AFINO_FAIL_STAGES=N` faz as N primeiras etapas serem recusadas.

**A DLL agora é compilada com o MSVC.** Ela já foi ouvida no PC de Vander, em 28/12/2026.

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

1. Acompanhar as issues da [v0.5.0-beta.1](https://github.com/vander-furtuna/afino/releases/tag/v0.5.0-beta.1), publicada em 31/12/2026. O registro está em [16-beta-release.md](16-beta-release.md).
2. Etapa 6: outros computadores, placas de som e jogos, com o roteiro de [15-compatibility-tests.md](15-compatibility-tests.md).

O site está no ar em <https://afino.vander.tec.br>, no repositório [afino-site](https://github.com/vander-furtuna/afino-site). O botão de baixar aponta para uma versão fixa: atualize o site a cada publicação, como diz o [16-beta-release.md](16-beta-release.md).

## Convenções

Estão no [CONTRIBUTING.md](../CONTRIBUTING.md): idioma, arquitetura, testes, Git Flow e commits. As decisões e os motivos estão em [adr](adr/README.md).

- Comentários do código em minúsculas e curtos.
- Nada de dados pessoais no código, nos commits ou nos testes.
