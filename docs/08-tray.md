# Bandeja

Código em `src/tray/tray.cpp`, `visual.h` e `src/core/preferences.h`. Funcionou no PC de Vander em 28/12/2026, com início automático, temas e escalas da tela. Falta o alto contraste.

## Como funciona

| Onde | O que faz |
| --- | --- |
| Clique esquerdo | Painel: ligar, desligar, trocar de preset, segurar para comparar, abrir a janela |
| Clique direito | Menu: ligar ou desligar, janela, configurações, sair |
| Atalho | Ctrl + Alt + F9, que a pessoa pode trocar |
| Início com o Windows | Opcional, desligado até a pessoa escolher. Abre só o ícone, sem a janela |
| Menu Iniciar | Abre a janela. Se o ícone não estiver lá, ele aparece junto |
| Sair | Devolve o som original |

O início usa a chave `Run` do usuário, sem administrador e sem tarefa agendada. O Windows não garante a rapidez, então o ajuste pode entrar alguns segundos depois do login.

## Painel

| Modelado | Programado, visto no Wine |
| --- | --- |
| ![Desenho](images/tray-light.png) | ![Painel no Wine](images/tray-panel-on-wine.png) |

O painel tem 340 px de largura: estado e saída em cima, chave, curva de 88 px, grade de presets com três botões por linha e a prévia da curva, nos mesmos grupos da janela, inclusive "Meus presets", e rodapé com três botões: "Segure para comparar", o que muda com o estado e um ícone de quadrado com seta, que abre a janela e mostra "Abrir janela" ao parar o mouse nele.

| Estado | Título | Botão do meio |
| --- | --- | --- |
| Ligado ou desligado | "Ligado" ou "Desligado" | "Opções", que abre o menu |
| Desligado só na saída em uso | "Desligado nesta saída" | |
| Saída sem o motor | "Fora desta saída de som" | "Adicionar" |
| Driver tirou o motor | "Uma saída precisa de reparo" | "Reparar" |
| Nenhuma saída | "Nenhuma saída de som" | "Adicionar" |
| Comparando | "Som original" | |

**Teclado:** o painel abre sem nada selecionado. O primeiro Tab vai para a chave. Assim, um espaço apertado para pausar a música não desliga o equalizador.

**Comparar:** enquanto o botão está apertado, o motor tira a curva e mantém o volume do preset. Sem isso, o original tocaria até 10,9 dB mais alto, e o mais alto costuma parecer melhor. Com o equalizador desligado, nada muda.

Pelo teclado: Tab troca de controle, setas escolhem o preset, Espaço aciona e Esc fecha.

## Onde o código difere do desenho

| Desenho | Código | Motivo |
| --- | --- | --- |
| Dois botões no rodapé | Três, com "Opções" entre os outros | Quem usa só o painel também chega ao menu |
| Quatro presets, com os da pessoa em cima | Os 17 de fábrica, com rolagem | Ainda não há preset personalizado |
| Atalho gravado pela pessoa | Três opções fixas: Ctrl + Alt + F9, Ctrl + Alt + E ou nenhum | Mais simples por enquanto |
| Ctrl + Alt + E como padrão | Ctrl + Alt + F9 | O Windows trata AltGr como Ctrl + Alt, e AltGr + E digita ° no teclado brasileiro |
| Configurações numa tela | Submenu: iniciar com o Windows, atalho, saídas de som e desinstalar | As mesmas opções estão também na janela |

## Sinal de vida e consumo

A cada 2 s, a bandeja abre as memórias que existirem, renova o sinal e reenvia o ajuste para as novas. A cada minuto, ela confere se alguma saída precisa de reparo. Se precisar, o ícone muda e o menu ganha "Reparar saída de som...".

A meta é até 10 MB de memória, e ela usou 2,5 MB no PC de Vander. Por isso ela é Win32 com GDI+, sem WinUI, e o painel só existe enquanto está aberto.
