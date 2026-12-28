# 0001: Portas e adaptadores

**Situação:** aceita em 28/12/2026.

## Contexto

As regras que ligam o motor a uma saída de som são a parte mais arriscada: um erro deixa restos no Windows ou tira o som. Elas viviam misturadas às chamadas do registro. O teste recortava trechos do código pelo texto em volta e trocava nomes para compilar fora do Windows, e quebrava quando uma função mudava de lugar.

## Decisão

- Dependências só para dentro: programas, `windows`, `application`, `core`.
- `application` define a porta `Registry`. `WindowsRegistry` a implementa, e os testes usam `FakeRegistry`.
- Portas são interfaces virtuais, porque o custo não importa perto de uma chamada ao registro. **No caminho do som não há porta nem chamada virtual nossa:** `Engine` é uma classe concreta.
- Uma porta nasce quando um teste ou um segundo adaptador precisa dela, e não por simetria.

## Consequências

- As 8.798 instalações simuladas rodam sobre o código de verdade, em cerca de 1 s.
- A janela em WinUI 3 reaproveita `core` e `application`.
- Ainda falta: serviço de som, saídas e memória dividida continuam em funções diretas do Windows, e a sequência de instalação está em `installer.cpp`. Devem ganhar portas quando esse código for mexido.
