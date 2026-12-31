# Funções e modos

Tudo aqui é [Proposta], salvo onde indicado. O pedido de Vander é um app amigável do iniciante ao avançado, com ajustes refinados e presets personalizados.

## Três modos, uma curva só

- **Simples:** escolher um preset e mexer em graves, médios, agudos e força do preset. Sem hertz nem Q na tela.
- **Faixas:** mover 10 controles verticais, um para cada região do som. Ideia de Vander, para quem quer mais que o simples sem digitar filtros.
- **Avançado:** arrastar pontos na curva ou digitar valores numa tabela de bandas. O tom do modo simples aparece sob a tabela, quando não está em zero, e pode virar filtro.

Trocar de modo não muda o som nem perde ajuste. O som só muda quando a pessoa move algo.

## Lista de funções

| Função | Primeira versão | Depois | Situação |
| --- | --- | --- | --- |
| Bandas | Até 20, de 20 Hz a 20 kHz, −24 a +24 dB, Q de 0,1 a 10 | Gráfico de 31 bandas | No motor e no modo avançado. 10 faixas fixas no modo Faixas |
| Filtros | Sino, prateleiras, passa-altas, passa-baixas, corte estreito | Convolução e fase linear | No motor e no modo avançado |
| Canais | Esquerdo e direito juntos | Ajuste separado, balanço, 5.1 e 7.1 | No motor, com a mesma curva em até 8 canais |
| Proteção | Pré-ganho automático, manual e limitador de picos | Volume percebido igualado | Pronto |
| Dispositivos | Um ajuste por saída, aplicado ao conectar | Microfone, regras por programa | Preset por saída na bandeja, em andamento |
| Comparação | Segurar para ouvir sem efeito | Comparar dois presets, A e B | Na bandeja, em andamento |
| Presets | Criar, duplicar, renomear, importar e exportar | Busca de correção por modelo de fone | Tela própria na janela, com criar, duplicar, salvar, renomear, apagar, importar e exportar |
| Acesso | Teclado, leitor de tela, contraste alto, português | Inglês e outros idiomas | Na bandeja: teclado e contraste. O painel ainda não fala com leitor de tela |

## Comportamentos modelados

**Modo simples**

- Escolher um preset zera graves, médios e agudos. A força fica como estava.
- No Plano, a força fica desativada e mostra "Sem preset", porque não há ganho para multiplicar.
- A curva responde na hora. A escala vertical vai de −14 a +14 dB, sem números.
- Escolher um preset ou mover um controle liga o equalizador, na janela e na bandeja. Quem escolhe um som quer ouvi-lo.
- A frase sob a curva muda com o estado: "Volume reduzido em 6,0 dB para não distorcer", "Ouvindo sem efeito" enquanto compara e "Som original" quando desligado.
- "Salvar como preset" cria um preset da pessoa com a curva atual, já com o tom e a força. Depois de salvar, o tom volta a zero e a força a 100%, e o som não muda.
- Salvar com o nome de um preset seu troca o ajuste dele. Os nomes dos presets do Afino não podem ser usados.
- "Renomear" e "Apagar" aparecem quando o preset em uso é da pessoa. Ao apagar, as saídas que o usavam passam para o Plano.

**Modo Faixas** [Implementado]

- As faixas são 31, 62, 125, 250 e 500 Hz, e 1, 2, 4, 8 e 16 kHz, de −12 a +12 dB.
- A primeira e a última também agem no que está além delas. São prateleiras em 44,5 Hz e 11,3 kHz; as outras são sinos com Q 1.
- O Afino calcula a posição dos controles que mais se aproxima do preset, já com o tom e a força. Um aviso diz que o formato é aproximado.
- Ao mover uma faixa, o som passa a ser o das 10 faixas. No modo Avançado, elas aparecem como 10 filtros.
- Cortes de graves ou agudos do preset, e filtros criados depois no Avançado, continuam tocando junto, com um aviso.
- Há desfazer, refazer, "Zerar faixas", "Descartar alterações" e "Salvar". Cada faixa movida é um passo.
- Com mais de 10 cortes, as faixas não cabem no limite de 20 filtros. A tela avisa e pede o modo Avançado.

**Modo avançado** [Implementado], salvo os dois últimos itens

- Cada filtro tem um número, igual no ponto da curva e na linha da tabela.
- O filtro escolhido fica com o ponto preenchido, a linha destacada e a curva dele tracejada.
- A caixa de seleção desliga o filtro sem apagar. Ao salvar, os desligados ficam de fora.
- Arrastar o ponto muda a frequência e o ganho. Ctrl e a roda do mouse mudam o Q. Dois cliques num lugar vazio criam um filtro.
- Pelo teclado, tudo se faz na tabela e nos campos: digitar, usar as setas para cima e para baixo, e apagar com Delete.
- Os campos aceitam "3200", "3,2 kHz" ou "3.2k". Um texto que não é número volta ao valor anterior.
- Há desfazer, refazer, "Descartar alterações", "Salvar", "Adicionar filtro" e o aviso "Alterações ainda não salvas".
- Desfazer também recupera os filtros perdidos ao trocar de preset, enquanto a janela estiver aberta.
- O pré-ganho automático pode ser desligado, para digitar um valor de −60 a +12 dB. Ele começa do valor automático, entra no desfazer e volta ao automático ao trocar de preset. Se ficar acima do automático, a tela avisa.
- Medidores esquerdo e direito e o pico de saída mostram se o limitador precisou segurar os picos.

**Presets**

- Filtros: Todos, Meus, Tradicionais e Profissionais.
- O painel ao lado mostra curva, explicação, número de filtros, pré-ganho e as ações "Usar em…", "Duplicar" e "Exportar".
- "Novo preset" põe a saída em uso no Plano e abre o modo Faixas. O nome só é pedido ao salvar. Desfazer traz de volta o ajuste anterior.
- "Duplicar" cria um preset da pessoa sem mudar o que está tocando. Copia o preset como está salvo, sem as alterações do momento. O nome sugerido é "Rock (cópia)", depois "Rock (cópia 2)".
- O Plano não tem "Duplicar" nem "Exportar", porque não tem filtros.
- "Importar" lê um arquivo de texto do AutoEq, do Equalizer APO ou do próprio Afino. Pede o nome, diz o que ficou de fora e não muda o som. O formato está em [10-data-and-formats.md](10-data-and-formats.md).
- "Exportar" grava o preset como está salvo, no mesmo formato.

**Dispositivos**

- Cada saída mostra o estado, o preset e uma chave própria.
- Saída desconectada continua na lista, com o ajuste guardado.
- Saída que perdeu o motor mostra o aviso e o botão "Reparar".
- Se o Windows mudar o identificador de uma saída depois de reinstalar o driver, o app compara nome e tipo e pergunta antes de reaproveitar o ajuste.
