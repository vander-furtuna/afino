# Nome, ícone e cores

## Nome [Decidido]

O app se chama **Afino**. Vem de afinar e de ter afinidade: o som do seu jeito. As outras opções foram Relevo e Prumo.

**Falta conferir** [Em aberto]: o registro da marca no INPI e o domínio.

## Ícone do app [Decidido]

![Ícone do Afino](images/icon.png)

Um diapasão em duas fitas que se encaixam, com volume e degradês, no estilo dos ícones novos da Microsoft. A cor é **Aurora** e não muda com o tema. A opção Coral foi descartada.

| Parte | Cores, do começo ao fim do degradê | Brilho |
| --- | --- | --- |
| Fita esquerda | `#B57BFF`, `#6D4BFF`, `#2F6BFF` | `#FF9BE8` |
| Fita direita | `#48E0FF`, `#1C9BFF`, `#1440C8` | `#A8FFF0` |
| Cabo | `#2A3FD0`, `#6A48F2` | |
| Curva de baixo e sombra | | `#35C6FF` e `#0B1060` |

Até 24 px, o ícone fica reto e mais grosso, para continuar legível. A partir de 32 px, ele é inclinado 16 graus.

| Arquivo | Uso |
| --- | --- |
| `icon/afino-aurora.ico` | Programas e atalhos. O mesmo arquivo está em `src/windows/afino.ico` |
| `icon/afino-aurora-16.png` a `-256.png` | Tamanhos soltos: 16, 20, 24, 32, 40, 48, 64, 128 e 256 |
| `icon/afino-aurora.svg` e `afino-aurora-small.svg` | Vetores, o normal e o de tamanho pequeno |
| `icon/icon.py` | Gera tudo. Precisa de `resvg_py` e `Pillow` |

As fitas não têm borda. Quem separa uma da outra é a sombra. Havia um contorno branco translúcido por dentro, retirado a pedido de Vander porque os ícones novos da Microsoft não usam isso.

Não use desfoque de SVG no ícone: alguns programas desenham quadrados no lugar da sombra. O script usa contornos finos empilhados.

## Ícone da bandeja [Proposta]

O mesmo diapasão, em traço de 2,8 numa caixa de 20 × 20:

```text
M5.5 2.4v5.6a4.5 4.5 0 0 0 9 0V2.4M10 12.5V17.7
```

O código arredonda a espessura e a posição das hastes para pixels inteiros, com no mínimo 2 pixels. Sem isso, a haste cai entre dois pixels e parece fina e apagada. O primeiro traço, de 1,7, ficou fino demais no PC de Vander.

| Estado | Desenho |
| --- | --- |
| Ligado | Na cor de destaque |
| Desligado | Na cor do texto da barra de tarefas, com um risco |
| Uma saída precisa de reparo | Com uma marca de aviso |

A cor segue o tema da barra de tarefas, que pode ser diferente do tema dos apps.

## Cores da interface [Decidido]

As cores são as da personalização do Windows. O app acompanha o claro, o escuro, o alto contraste e a cor de destaque, sem ajuste próprio.

**No WinUI 3,** use os recursos prontos do tema, como `AccentFillColorDefaultBrush` e `TextOnAccentFillColorPrimaryBrush`. O Windows já calcula os tons da cor de destaque para cada tema.

**Na bandeja,** que é Win32, o código lê a paleta em `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Accent`, valor `AccentPalette`: 8 cores de 4 bytes. A posição 1 serve ao tema escuro e a 4, ao claro. [Implementado], e conferido no Windows, com outra cor de destaque.

Cores neutras das telas, com o azul padrão do Windows como exemplo de destaque:

| Uso | Claro | Escuro |
| --- | --- | --- |
| Fundo da janela | `#F3F3F3` | `#202020` |
| Área de conteúdo | `#FAFAFA` | `#272727` |
| Cartão | `#FFFFFF` | `#2F2F2F` |
| Painel da bandeja | `#FCFCFC` | `#2C2C2C` |
| Borda | `#E5E5E5` | `#3A3A3A` |
| Controle e borda do controle | `#FFFFFF`, `#D1D1D1` | `#373737`, `#4A4A4A` |
| Texto e texto de apoio | `#1B1B1B`, `#5D5D5D` | `#FFFFFF`, `#C8C8C8` |
| Item escolhido | `#E9E9E9` | `#343434` |
| Destaque e texto sobre ele | `#005FB8`, `#FFFFFF` | `#60CDFF`, `#000000` |
| Preenchimento da curva | `#DCE9F5` | `#28414E` |
| Linhas da grade | `#ECECEC` | `#3B3B3B` |
| Trilho de controle desligado | `#868686` | `#9A9A9A` |
| Aviso, fundo e texto | `#FFF4CE`, `#5C4400` | `#433519`, `#FCE9B0` |

A prancha que simula outras cores de destaque clareia ou escurece a cor até o contraste chegar a 4,5 contra o cartão. O WinUI usa os tons do Windows em vez disso.
