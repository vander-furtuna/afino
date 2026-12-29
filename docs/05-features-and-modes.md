# Funções e modos

Tudo aqui é [Proposta], salvo onde indicado. O pedido de Vander é um app amigável do iniciante ao avançado, com ajustes refinados e presets personalizados.

## Dois modos, uma curva só

- **Simples:** escolher um preset e mexer em graves, médios, agudos e força do preset. Sem hertz nem Q na tela.
- **Avançado:** arrastar pontos na curva ou digitar valores numa tabela de bandas. O tom do modo simples entra na tabela como três bandas fixas, quando não está em zero.

Trocar de modo não muda o som nem perde ajuste.

## Lista de funções

| Função | Primeira versão | Depois | Situação |
| --- | --- | --- | --- |
| Bandas | Até 20, de 20 Hz a 20 kHz, −24 a +24 dB, Q de 0,1 a 10 | Gráfico de 31 bandas | No motor. Falta a tela |
| Filtros | Sino, prateleiras, passa-altas, passa-baixas, corte estreito | Convolução e fase linear | No motor. Falta a tela |
| Canais | Esquerdo e direito juntos | Ajuste separado, balanço, 5.1 e 7.1 | No motor, com a mesma curva em até 8 canais |
| Proteção | Pré-ganho automático, manual e limitador de picos | Volume percebido igualado | Automático e limitador no motor. Falta o manual na tela |
| Dispositivos | Um ajuste por saída, aplicado ao conectar | Microfone, regras por programa | Preset por saída na bandeja, em andamento |
| Comparação | Segurar para ouvir sem efeito | Comparar dois presets, A e B | Na bandeja, em andamento |
| Presets | Criar, duplicar, renomear, importar e exportar | Busca de correção por modelo de fone | Tela própria na janela, com salvar, renomear e apagar. Importação de texto só na linha de comando |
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

**Modo avançado**

- Cada banda tem um número, igual no ponto da curva e na linha da tabela.
- A banda escolhida fica com o ponto preenchido, a linha destacada e a curva dela tracejada.
- A caixa de seleção desliga a banda sem apagar. O menu de três pontos guarda as outras ações da banda.
- Há desfazer, refazer, "Salvar", "Adicionar banda" e o aviso "Alterações ainda não salvas".
- O pré-ganho automático pode ser desligado, para digitar o valor.
- Medidores esquerdo e direito e o pico de saída mostram se há distorção.

**Presets**

- Filtros: Todos, Meus, Tradicionais e Profissionais.
- O painel ao lado mostra curva, explicação, número de filtros, pré-ganho e as ações "Usar em…", "Duplicar" e "Exportar".

**Dispositivos**

- Cada saída mostra o estado, o preset e uma chave própria.
- Saída desconectada continua na lista, com o ajuste guardado.
- Saída que perdeu o motor mostra o aviso e o botão "Reparar".
- Se o Windows mudar o identificador de uma saída depois de reinstalar o driver, o app compara nome e tipo e pergunta antes de reaproveitar o ajuste.
