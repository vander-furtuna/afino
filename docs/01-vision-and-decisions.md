# Visão e decisões

## Objetivo [Decidido]

O pedido de Vander, em 28/12/2026:

> criar uma aplicação de equalizador de áudio NATIVA de windows com win ui 3 que consuma pouca ram, que tenha um bom layout. O equalizador deve ser amigável para usuários convencionais até usuários avançados, com ajustes refinados, possibilidade de criação de presets personalizados e também contendo presets padrões baseados em curvas de audio mais tradicionais e também profissionais. Quero que o usuário tenha total liberdade e facilidade de iniciar e desativar o equalizador, além de poder configurar pra funcionar na inicialização, além de um processo de desinstalação sem dor de cabeça.

A ordem do trabalho também foi pedida: primeiro modelar bem, depois ir para o código.

## O que Vander decidiu

| Tema | Decisão |
| --- | --- |
| Motor de áudio | Próprio, em vez de usar o Equalizer APO por baixo |
| Janela | WinUI 3 em C++, nativa, leve em memória |
| Nome | Afino |
| Ícone | Diapasão, com a pegada da nova identidade de ícones da Microsoft, na cor Aurora |
| Cores da interface | As mesmas da personalização do Windows |
| Testes | No próprio PC, e não em máquina virtual |
| Código | Repositório privado `vander-furtuna/afino`, com pull requests. O merge é dele |
| Etapas | Autorizou o motor completo e, depois, a bandeja e o instalador |
| Código aberto | O projeto será aberto, com licença Apache 2.0 e verificação automática no GitHub |
| Idioma | Estrutura, código e Git em inglês. Guias e textos do app em português |
| Fluxo | Git Flow |
| Instalador | Manter o próprio, em vez do Inno Setup |
| Atalho padrão | Ctrl + Alt + F9. Ctrl + Alt + E continua no menu |
| Volume do som original | Igualado ao do preset só em "Segure para comparar". Desligar e sair devolvem o som original de verdade |
| Equalizer APO | O instalador avisa sempre que ele estiver no computador |
| Ligar e desligar | Chave geral na bandeja. A chave de cada saída fica na tela de dispositivos da janela |
| Versão do Windows | O 11. O 10 entra como compatível depois de passar no [teste básico](15-compatibility-tests.md) num computador real |
| Continuação | Assume o desenvolvimento localmente, com o Claude Code |

## O que é proposta [Proposta]

| Tema | Proposta | Motivo |
| --- | --- | --- |
| Assinatura do motor | Sem assinatura na primeira versão, com aviso na instalação | Assinar exige empresa e certificado EV, e pagar não garante a aprovação |
| Regra de uso | O equalizador funciona enquanto o ícone está na bandeja | Uma regra só, fácil de entender |
| Tipo de instalador | Clássico, e não MSIX | O MSIX não aceita mudanças no registro da máquina nem módulos carregados por outros processos |
| Modos | Simples, Faixas e Avançado mostram a mesma curva | Ninguém perde o ajuste ao trocar de modo |
| Ajuste por saída | Cada fone ou caixa guarda o próprio preset | Fones diferentes pedem ajustes diferentes |

## Metas [Proposta]

| Situação | Meta | Medido até agora |
| --- | --- | --- |
| Bandeja, com a janela fechada | Até 10 MB | Até 2,5 MB com uso do painel, e 1,7 MB depois de quase 3 horas |
| Janela aberta | Até 120 MB | 109 MB no total e 37 MB só dela, ao abrir. Depois de abrir as quatro telas e uma lista, 136 MB e 52 MB, acima da meta. Com o modo avançado aberto, 127 MB e 47 MB; com os três modos abertos, 135 MB e 56 MB |
| Memória extra no `audiodg.exe` | Até 5 MB | 3 MB com o protótipo. No motor completo, ficou estável por 10 minutos, sem comparação com e sem |
| Processador, tocando música | Até 1% de um núcleo | 0,038% só no motor, no preset Plano |
| Atraso acrescentado | Abaixo de 1 ms | O motor informa zero. Falta medir por gravação |
| Erro da curva | Até 0,5 dB, de 20 Hz a 20 kHz | 0,000 dB no teste sem instalar. Falta medir por gravação |
| Desinstalação | Diferença zero no registro e nas pastas | Passou com a linha de comando. O desinstalador do app ainda não |

Referência publicada para a janela: 155 MB em repouso num app WinUI 3 de porte médio. O WinUI 3 também tem um vazamento conhecido ao redimensionar a janela, de 138,7 MB num teste. A correção entrou no código da Microsoft em 22/12/2026, e a versão que a traz não foi identificada. Encerrar o processo da janela ao fechar também devolve essa memória. As fontes estão no [anexo](original-design.md).
