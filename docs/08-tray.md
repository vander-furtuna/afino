# Bandeja

Código em `src/tray/tray.cpp`, `visual.h` e `src/core/preferences.h`. **Em andamento:** funcionou no PC de Vander em 28/12/2026. Falta testar o início com o Windows, os temas e a escala da tela.

## Como funciona

| Onde | O que faz |
| --- | --- |
| Clique esquerdo | Painel: ligar, desligar, trocar de preset, segurar para comparar |
| Clique direito | Menu: ligar ou desligar, janela, configurações, sair |
| Atalho | Ctrl + Alt + E, que a pessoa pode trocar |
| Início com o Windows | Opcional, desligado até a pessoa escolher. Abre só o ícone |
| Sair | Devolve o som original |

O início usa a chave `Run` do usuário, sem administrador e sem tarefa agendada. O Windows não garante a rapidez, então o ajuste pode entrar alguns segundos depois do login.

## Painel

| Modelado | Programado, visto no Wine |
| --- | --- |
| ![Desenho](images/tray-light.png) | ![Painel no Wine](images/tray-panel-on-wine.png) |

O painel tem 340 px de largura: estado e saída em cima, chave, curva de 88 px, lista de presets com linhas de 36 px e rodapé com dois botões.

| Estado | Título | Botão da direita |
| --- | --- | --- |
| Ligado ou desligado | "Ligado" ou "Desligado" | "Opções", que abre o menu |
| Saída sem o motor | "Fora desta saída de som" | "Adicionar" |
| Driver tirou o motor | "Uma saída precisa de reparo" | "Reparar" |
| Nenhuma saída | "Nenhuma saída de som" | "Adicionar" |
| Comparando | "Som original" | |

Pelo teclado: Tab troca de controle, setas escolhem o preset, Espaço aciona e Esc fecha.

## Onde o código difere do desenho

| Desenho | Código | Motivo |
| --- | --- | --- |
| Botão "Abrir" e item "Abrir janela" | Não existem | A janela ainda não existe. Entram na etapa 4 |
| Quatro presets, com os da pessoa em cima | Os 17 de fábrica, com rolagem | Ainda não há preset personalizado |
| Atalho gravado pela pessoa | Três opções fixas: Ctrl + Alt + E, Ctrl + Alt + F9 ou nenhum | Mais simples por enquanto |
| Configurações numa tela | Submenu: iniciar com o Windows, atalho, saídas de som e desinstalar | A tela é da etapa 4 |

## Sinal de vida e consumo

A cada 2 s, a bandeja abre as memórias que existirem, renova o sinal e reenvia o ajuste para as novas. A cada minuto, ela confere se alguma saída precisa de reparo. Se precisar, o ícone muda e o menu ganha "Reparar saída de som...".

A meta é até 10 MB de memória, e ela usou 2,5 MB no PC de Vander. Por isso ela é Win32 com GDI+, sem WinUI, e o painel só existe enquanto está aberto.
