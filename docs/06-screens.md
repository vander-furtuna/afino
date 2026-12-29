# Telas

As telas são [Proposta] e Vander as viu. A única mudança que ele pediu foi seguir as cores de personalização do Windows. Da janela, o modo simples já existe em código.

Os textos, cores e medidas exatos estão em `screen-sources/`. As imagens usam a fonte Inter no lugar da Segoe UI, que é da Microsoft. No app, use a Segoe UI Variable.

## Medidas comuns

| Item | Valor |
| --- | --- |
| Janela | 1200 × 760 |
| Barra de título | 48 px, com o ícone em 20 px e o nome em 12 px |
| Menu lateral | 232 px. Itens com 36 px, ícone de 16 px e marca de 3 × 16 px na cor de destaque |
| Conteúdo | Margem de 28 px em cima e 40 px dos lados, canto de 8 px |
| Título da página | 28/36 px, peso 600, Segoe UI Variable Display |
| Texto | 14/20 px. Apoio em 12/16 px |
| Botões e listas | 32 px de altura, canto de 4 px |
| Cartões e curva | Canto de 8 px |
| Chave | 40 × 20 px |

A chave "Ligado" e o atalho ficam no topo do menu lateral, em todas as telas.

## Ações destrutivas [Implementado]

A pedido de Vander, tudo o que apaga, descarta ou remove segue o padrão do Windows: vermelho, com um ícone.

| Ícone | Ações |
| --- | --- |
| Lixeira | Apagar preset, apagar filtro e desinstalar |
| X | Descartar alterações |

- "Zerar faixas" fica de fora: só leva os controles ao zero e não apaga nada salvo.
- Nos botões da janela, a cor é a crítica do Windows, que é mais clara no tema escuro. Em alto contraste, valem as cores da pessoa.
- Na confirmação, o botão "Apagar" é todo vermelho, e Enter escolhe "Cancelar". No instalador, Enter também cancela a desinstalação.
- No menu da bandeja e nos diálogos do instalador, só a lixeira é vermelha. O texto é desenhado pelo próprio Windows.
- Ação nova desse tipo na janela usa o estilo `DestructiveButton`, com o ícone em `Tag`.

## 1. Modo simples

![Modo simples, claro](images/simple-light.png)

![Modo simples, escuro](images/simple-dark.png)

De cima para baixo: nome da saída em uso, troca entre Simples e Avançado, "Segure para comparar", curva de 888 × 248, frase de estado, lista de presets em grupos, "Salvar como preset" e quatro controles deslizantes.

A lista desta tela tem 16 presets. O Cinema (curva X) ficou de fora do modo simples no desenho. [Em aberto]

**O que mudou no código, em 29/12/2026:** a pedido de Vander, a lista de presets virou uma grade de botões com a prévia da curva, na janela e no painel da bandeja. Por isso a página rola, e os 26 presets aparecem, inclusive o Cinema. O menu lateral já existe, com Equalizador, Presets, Dispositivos e Configurações, e a troca entre Simples, Faixas e Avançado fica no topo do Equalizador.

**Modo Faixas:** não estava no desenho. Vander pediu um meio-termo entre os dois, com bandas fixas e controles verticais. A tela tem a curva com números, 10 controles com o ganho em cima e a frequência embaixo, e os mesmos botões do Avançado, com "Zerar faixas" no lugar de "Adicionar filtro".

## 2. Modo avançado

![Modo avançado, claro](images/advanced-light.png)

![Modo avançado, escuro](images/advanced-dark.png)

Curva com linhas em 50, 100, 200, 500, 1k, 2k, 5k e 10k, e escala de −12 a +12 dB. A tabela tem caixa de seleção, número, filtro, frequência, ganho, Q e mais opções, em linhas de 36 px. À direita, pré-ganho e medidores.

O exemplo desenhado: LS 105 Hz +6 dB Q 0,71; PK 210 Hz −1,5 dB Q 1; PK 3,2 kHz −2,5 dB Q 2; PK 6,1 kHz −3,5 dB Q 4; HS 10 kHz +2 dB Q 0,71.

**O que difere no código:**

| Desenho | Código | Motivo |
| --- | --- | --- |
| Campos dentro da linha escolhida | Painel ao lado, com tipo, frequência, ganho e Q | Cabe em janela estreita e gasta menos memória |
| Menu de três pontos | Botão "Apagar filtro" no painel | Só havia essa ação |
| Ponto sobre a curva somada | Ponto na altura do ganho do filtro | O ponto acompanha o mouse, inclusive nas prateleiras |
| Escala fixa de 12 dB | Passa para 24 dB quando um filtro precisa | Os ganhos vão até 24 dB |
| "Banda" | "Filtro" | É a palavra das outras telas |
| Pré-ganho manual e medidores | Só a frase com o volume reduzido | Falta decidir o aviso de distorção, e os medidores pedem campos novos no motor |

A janela sempre abre no modo Simples.

## 3. Presets

![Presets, claro](images/presets-light.png)

![Presets, escuro](images/presets-dark.png)

Cada linha tem 48 px, com uma miniatura da curva de 72 × 28, o nome e a origem. O painel de detalhes tem 304 px.

**O que difere no código:**

- Há também o filtro "Rápidos", para os ajustes rápidos, que vieram depois do desenho.
- O preset em uso mostra "Em uso" no lugar da origem.
- O painel acompanha a rolagem. Numa janela estreita, ele vai para cima da lista.
- "Renomear" e "Apagar" aparecem nos presets da pessoa, mesmo que não estejam em uso.
- "Importar" e "Exportar" são da etapa 5. "Novo preset" e "Duplicar" são o próximo passo, agora que o modo avançado edita os filtros. Enquanto isso, a pessoa muda um preset qualquer e o salva com outro nome.

## 4. Dispositivos

![Dispositivos, claro](images/devices-light.png)

![Dispositivos, escuro](images/devices-dark.png)

| Estado da saída | Texto |
| --- | --- |
| Tocando agora | Em uso agora |
| Desconectada | Desconectado, ajuste guardado |
| Perdeu o motor | Precisa de reparo, e o aviso no topo com "Reparar" |
| Chave desligada | Som original |

No rodapé: "Programas que usam ASIO ou o modo exclusivo tocam sem o equalizador."

**O que difere no código:**

- "Escolher saídas" fica no topo da tela e abre o programa de manutenção, que põe e tira o motor.
- O aviso no topo é o mesmo em todas as telas.
- A saída em uso vem primeiro, e as desconectadas, por último. Só aparecem as que têm o motor.
- Escolher um preset liga a chave daquela saída, mas não a chave geral, porque a saída pode não estar tocando.
- A chave do menu fala da saída em uso. Se só ela estiver desligada, o menu mostra "Só nesta saída", e ligar no menu, no painel ou no atalho liga as duas chaves.

## 5. Configurações

![Configurações, claro](images/settings-light.png)

![Configurações, escuro](images/settings-dark.png)

| Grupo | Item | Controle |
| --- | --- | --- |
| Uso | Iniciar com o Windows. Abre só o ícone da bandeja, sem janela | Chave, desligada até a pessoa escolher |
| Uso | Ao fechar a janela. O equalizador segue ligado pela bandeja | Lista, com "Continuar na bandeja" |
| Uso | Ligar ou desligar de qualquer lugar | Botão que grava outro atalho |
| Som | Proteção contra distorção. Baixa o volume antes do reforço e segura os picos | Chave |
| Motor de áudio | Versão e em quantas saídas funciona | "Reparar" |
| Motor de áudio | Desinstalar. A pessoa escolhe se guarda os presets | "Desinstalar" |

O desenho mostra "Iniciar com o Windows" ligado só como exemplo.

**O que difere no código:**

| Desenho | Código | Motivo |
| --- | --- | --- |
| Botão que grava outro atalho | Lista com as três opções da bandeja | Mais simples por enquanto |
| "Ao fechar a janela" | Não existe | Só haveria uma opção: o equalizador sempre segue pela bandeja |
| "Proteção contra distorção" | Não existe | Falta decidir o aviso de quando o som pode distorcer. É a pergunta 19 de [13-open-questions.md](13-open-questions.md) |
| | "Sobre", com versão, licença e créditos | Os créditos precisam aparecer no app |

Reparar, escolher saídas e desinstalar são do programa de manutenção, que pede a permissão de administrador e fecha a janela quando precisa.

## 6. Bandeja

![Bandeja, claro](images/tray-light.png)

![Bandeja, escuro](images/tray-dark.png)

Os detalhes e o que já foi programado estão em [08-tray.md](08-tray.md).

Os desenhos mostram o atalho Ctrl + Alt + E. O padrão mudou depois para Ctrl + Alt + F9.
