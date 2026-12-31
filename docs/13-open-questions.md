# O que falta modelar

Perguntas em aberto, com opções. As que Vander já decidiu estão marcadas. Quando houver uma sugestão, ela está marcada como tal.

## Antes de fechar a etapa 3

As perguntas 1 a 5 foram decididas por Vander em 28/12/2026: instalador, atalho, volume do som original, aviso do Equalizer APO e chave por saída. As respostas estão em [01-vision-and-decisions.md](01-vision-and-decisions.md). A numeração das outras não mudou.

## Etapa 4: janela, modo simples e presets

**6. Linguagem da janela.** [Decidido] C++, depois de medir as duas. Veja a decisão [0006](adr/0006-window-in-cpp.md).

**7. Só Windows 11, ou 10 também?** [Decidido] O 10 entra como compatível depois que o teste básico de [15-compatibility-tests.md](15-compatibility-tests.md) passar num computador real com ele. Até lá, nada é anunciado. A modelagem sugere só o 11 no começo. Em 30/12/2026, todos os testes do roteiro passaram numa máquina virtual com Windows 10.

**8. O Windows App SDK vai junto ou é instalado à parte?** [Decidido] Junto, só com as partes usadas. Veja a decisão [0008](adr/0008-window-carries-its-runtime.md).

**9. Quem guarda o ajuste?** [Decidido] A bandeja. A janela pede as mudanças a ela e a abre se estiver fechada. Veja a decisão [0007](adr/0007-tray-owns-the-settings.md).

**10. O preset Cinema (curva X) aparece no modo simples?** Hoje aparece, na grade com todos os presets. O desenho original o deixava de fora.

**11. A força do preset deve alcançar filtros sem ganho?** Hoje, em 0%, o passa-altas do Voz clara continua. As opções são deixar, desligar o filtro em 0% ou mover a frequência aos poucos.

**12. O que a força e o tom guardam?** Cada saída guarda os seus. Ao trocar de preset, o tom volta a zero, como no desenho. Continua em aberto se cada saída deveria lembrar o tom de cada preset.

**13. Primeira abertura.** A janela abre logo depois da instalação. Uma apresentação não foi desenhada. Falta decidir se há uma tela de boas-vindas, se ela pergunta o tipo de fone e se oferece iniciar com o Windows.

**14. Telas que faltam desenhar:** nenhum dispositivo, lista de presets vazia, erro ao importar, confirmação ao apagar, salvar como, gravar atalho, janela estreita e texto grande.

## Etapa 5: modo avançado

**15. Como mexer nos pontos?** Proposta em uso: arrastar muda frequência e ganho, Ctrl e a roda mudam o Q, dois cliques criam um filtro, e o teclado usa a tabela e os campos. Continua em aberto se Shift deve travar um eixo.

**16. Salvar ou aplicar na hora?** Proposta em uso: aplica na hora. Ao fechar, as alterações ficam guardadas naquela saída. Ao trocar de preset, saem, e "Desfazer" as traz de volta enquanto a janela estiver aberta.

**17. O que há no menu de três pontos da banda?** Ainda não há menu, só "Apagar filtro". Sugestão para depois: duplicar e ouvir só este filtro.

**18. Os medidores.** Feito: o motor informa o pico de cada lado e quanto o limitador segurou. Aparecem só no modo Avançado.

**19. Limitador desligado e pré-ganho manual.** Proposta em uso: o limitador não pode ser desligado. Se o pré-ganho manual passa do automático, a tela avisa que o som pode perder impacto, e o texto dos medidores diz quanto o limitador segurou.

**20. A exportação sai em JSON, em texto ou nos dois?** Proposta em uso: só em texto, o mesmo do Equalizer APO e do AutoEq. O JSON só faria falta se um preset passasse a guardar algo que o texto não tem.

## Etapa 6 e distribuição

**21. Assinar?** Perguntar à Microsoft se ela assina um efeito de uso geral antes de gastar. Sem assinatura, há o aviso do SmartScreen e a chave da proteção ligada. Para o instalador, Vander deixou a assinatura para depois, em 30/12/2026. O rascunho do pedido gratuito à SignPath Foundation está na branch `docs/code-signing-draft`.

**22. Como distribuir?** Decidido: Releases do GitHub, como beta, com o repositório público. O preparo está em [16-beta-release.md](16-beta-release.md). O winget fica para depois.

**23. Atualizações.** Falta decidir se o app confere versões novas, e como. A bandeja hoje não acessa a internet.

**24. Preço.** Não foi discutido. A licença foi decidida: Apache 2.0. O crédito dos presets do Android está em `NOTICE` e aparece nas configurações da janela.

**25. Marca e domínio de Afino.** Falta conferir no INPI e em registros de domínio.

**26. Compilação automática no GitHub.** Decidido: sim. Está em `.github/workflows/ci.yml` e começa a rodar quando for enviada ao GitHub.

## Para depois da primeira versão

Gráfico de 31 bandas, convolução, fase linear, canais separados, 5.1 e 7.1, volume percebido igualado, microfone, regras por programa, comparação A e B, busca de correção por modelo de fone e outros idiomas.
