# 0008: A janela leva as partes do Windows App SDK que usa

**Situação:** aceita em 29/12/2026, por escolha de Vander.

## Contexto

A janela em WinUI 3 precisa do Windows App SDK, que não vem no Windows. Havia três formas de entregá-lo:

| Forma | Instalador | No disco | Internet | Ao desinstalar |
| --- | --- | --- | --- | --- |
| **Só as partes usadas, ao lado da janela** | 16 MB | 49 MB | Não | Sai tudo |
| Pacote completo dentro do instalador | Cerca de 48 MB | 116 MB | Não | O pacote fica |
| Baixar o instalador da Microsoft | 1 MB, mais 120 MB baixados | 116 MB | Sim | O pacote fica |

A primeira foi medida contra a janela que usa o componente do Windows, com três aberturas de cada: 34 MB contra 35 MB só dela, e o mesmo tempo para abrir.

## Decisão

- As partes vão ao lado da janela, em `C:\Program Files\Afino\janela`. O instalador as carrega comprimidas num arquivo CAB, que o próprio Windows abre.
- O CMake monta a pasta com os pacotes que já baixava: copia os arquivos, junta os três arquivos de recursos com o `makepri` e escreve no manifesto da janela a lista de classes de cada DLL. É o mesmo que o Visual Studio faz num app "self-contained".
- Ficam de fora os programas e o serviço de notificações, que só funcionam com o componente instalado, e os textos em idiomas que não são português nem inglês.
- A janela é gravada antes de o som parar, porque é a parte mais demorada.

## Consequências

- O app não depende de nada instalado à parte, e a desinstalação continua sem deixar restos.
- **As correções de segurança do Windows App SDK não chegam sozinhas.** Cada uma pede uma versão nova do Afino, com a versão e o SHA-256 trocados em `cmake/WindowsAppSdk.cmake`.
- Essas partes são da Microsoft e não são de código aberto. A licença delas vai na pasta da janela, e o instalador avisa. O código do Afino continua sob a Apache 2.0.
- O programa de manutenção leva uma cópia das partes para poder reparar. Por isso, o app ocupa cerca de 66 MB no disco.
- O teste da janela não é mais pulado em computador nenhum, e confere que nada vem do componente instalado no Windows.
