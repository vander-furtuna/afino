# O que falta modelar

Perguntas em aberto, com opções. As que Vander já decidiu estão marcadas. Quando houver uma sugestão, ela está marcada como tal.

## Antes de fechar a etapa 3

As perguntas 1 a 5 foram decididas por Vander em 28/12/2026: instalador, atalho, volume do som original, aviso do Equalizer APO e chave por saída. As respostas estão em [01-vision-and-decisions.md](01-vision-and-decisions.md). A numeração das outras não mudou.

## Etapa 4: janela, modo simples e presets

**6. Linguagem da janela.**

- **C# com WinUI 3:** mais rápido de escrever e com mais exemplos. Gasta mais memória.
- **C++/WinRT com WinUI 3:** mais leve e reaproveita os cabeçalhos do motor. É mais trabalhoso.

A meta é até 120 MB com a janela aberta. Uma janela vazia em cada linguagem mostraria a diferença antes da escolha.

**7. Só Windows 11, ou 10 também?** A modelagem sugere só o 11 no começo.

**8. O Windows App SDK vai junto ou é instalado à parte?** Junto, o app fica maior e não depende de nada. À parte, fica menor, mas a instalação ganha um passo.

**9. Quem guarda o ajuste, a janela ou a bandeja?**

- A bandeja é a dona, e a janela pede as mudanças a ela. Evita dois programas escrevendo ao mesmo tempo no motor, que aceita um só.
- Os dois gravam no mesmo arquivo, com aviso de mudança.

Se a pessoa abrir a janela sem a bandeja, a janela abre a bandeja junto?

**10. O preset Cinema (curva X) aparece no modo simples?** No desenho, não. Ele serve para conferir mixagem, e não para ouvir melhor.

**11. A força do preset deve alcançar filtros sem ganho?** Hoje, em 0%, o passa-altas do Voz clara continua. As opções são deixar, desligar o filtro em 0% ou mover a frequência aos poucos.

**12. O que a força e o tom guardam?** Falta definir se, ao trocar de preset, o tom volta a zero sempre, como no desenho, ou se cada saída lembra o tom de cada preset.

**13. Primeira abertura.** Não foi desenhada. Falta decidir se há uma tela de boas-vindas, se ela pergunta o tipo de fone e se oferece iniciar com o Windows.

**14. Telas que faltam desenhar:** nenhum dispositivo, lista de presets vazia, erro ao importar, confirmação ao apagar, salvar como, gravar atalho, janela estreita e texto grande.

## Etapa 5: modo avançado

**15. Como mexer nos pontos?** Falta definir: a roda do mouse muda o Q? Duplo clique cria ou zera a banda? Shift trava um eixo? Como fazer tudo pelo teclado?

**16. Salvar ou aplicar na hora?** O desenho aplica na hora e avisa "Alterações ainda não salvas". Falta definir o que acontece ao fechar ou trocar de preset sem salvar.

**17. O que há no menu de três pontos da banda?** Sugestão: duplicar, zerar o ganho, ouvir só esta banda e apagar.

**18. Os medidores.** O motor informa energia e a maior redução do limitador, não o pico de cada canal. Para os medidores E e D do desenho, a memória dividida precisa de campos novos.

**19. Limitador desligado e pré-ganho manual.** Falta decidir que aviso aparece quando o ajuste pode distorcer.

**20. Os nomes dos tipos no JSON,** e se a exportação sai em JSON, em texto ou nos dois.

## Etapa 6 e distribuição

**21. Assinar?** Perguntar à Microsoft se ela assina um efeito de uso geral antes de gastar. Sem assinatura, há o aviso do SmartScreen e a chave da proteção ligada.

**22. Como distribuir?** Página no GitHub, site próprio ou winget. O repositório é privado hoje.

**23. Atualizações.** Falta decidir se o app confere versões novas, e como. A bandeja hoje não acessa a internet.

**24. Preço.** Não foi discutido. A licença foi decidida: Apache 2.0. O crédito dos presets do Android está em `NOTICE` e precisa aparecer no app.

**25. Marca e domínio de Afino.** Falta conferir no INPI e em registros de domínio.

**26. Compilação automática no GitHub.** Decidido: sim. Está em `.github/workflows/ci.yml` e começa a rodar quando for enviada ao GitHub.

## Para depois da primeira versão

Gráfico de 31 bandas, convolução, fase linear, canais separados, 5.1 e 7.1, volume percebido igualado, microfone, regras por programa, comparação A e B, busca de correção por modelo de fone e outros idiomas.
