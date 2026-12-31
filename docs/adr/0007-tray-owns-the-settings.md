# 0007: A bandeja é a dona do ajuste

**Situação:** aceita em 29/12/2026, por escolha de Vander.

## Contexto

O motor aceita um só programa por vez, e o ajuste é guardado num arquivo da pessoa. Com a janela, dois programas poderiam gravar nos dois lugares ao mesmo tempo.

## Decisão

- Só a bandeja fala com o motor e grava as preferências.
- A janela pede uma mudança, e a bandeja responde com o estado real. A janela mostra essa resposta, e não o que foi clicado.
- A conversa usa a mensagem `WM_COPYDATA` do Windows, com textos curtos. O formato está em `src/application/window_messages.h`, em C++ puro, e o envio em `src/windows/window_link.h`.
- Se a bandeja estiver fechada quando a janela abre, a janela a abre. Se a pessoa sair pelo ícone depois, a janela avisa e oferece um botão, sem reabrir sozinha.

## Consequências

- Os presets da pessoa vão da bandeja para a janela no mesmo texto do arquivo, só quando mudam.
- Nada novo no registro, em arquivos ou na rede.
- Qualquer programa da mesma pessoa pode pedir a troca de preset. Ele só consegue o que a janela faz: escolher um preset de fábrica, mudar tom e força dentro dos limites, comparar, ligar ou desligar e salvar, renomear ou apagar presets da pessoa.
- Ao mover um controle, o som muda na hora, e a bandeja grava o arquivo meio segundo depois do último movimento.
- Se a janela fechar no meio de uma comparação, a bandeja percebe em até 2 segundos e volta ao preset.
- O Windows bloqueia mensagens de um programa comum para um de administrador. A janela e a bandeja liberam só `WM_COPYDATA`, para funcionar quando uma delas é aberta por um Terminal de administrador.
- Uma bandeja de versão anterior não entende os pedidos. A janela percebe e avisa.
- A janela se lembra de uma só bandeja, e a bandeja de uma só janela. Abrir a janela de novo traz a primeira para a frente.
