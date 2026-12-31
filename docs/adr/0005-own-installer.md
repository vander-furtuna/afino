# 0005: Instalador próprio

**Situação:** aceita em 28/12/2026, por escolha de Vander.

## Contexto

A modelagem previa o Inno Setup. O código seguiu com um instalador próprio, porque o trabalho começou fora do Windows. A parte arriscada, que é ligar o motor às saídas de som e desfazer isso, seria nossa nos dois casos.

## Decisão

Manter o instalador próprio, em `src/installer`. Ele leva a DLL e a bandeja dentro de um só arquivo, que fica na pasta do app para reparar, mudar as saídas e desinstalar.

## Consequências

- Já instalou e desinstalou num Windows sem deixar restos. Uma troca faria esse teste recomeçar.
- O que o Inno Setup daria pronto, como arquivos, atalho e entrada em Aplicativos, é código nosso para manter e testar.
- O instalador ainda não tem assinatura digital, e o Windows pode mostrar um aviso.
