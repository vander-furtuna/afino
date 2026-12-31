# Presets

São 26: o Plano, 9 ajustes rápidos, 8 tradicionais e 8 profissionais. [Implementado] em `src/core/presets.h`. A escolha das curvas é [Proposta]; ter presets tradicionais e profissionais é pedido de Vander.

**Vander ouviu todos os presets com música** e deu a escuta por concluída em 29/12/2026. Os números também foram calculados e conferidos.

Presets de fábrica não mudam. Ao duplicar, a cópia é da pessoa. [Implementado]

## Plano

Nenhum filtro, pré-ganho 0 dB.

## Tradicionais

Cinco sinos com Q 0,7. Os ganhos vêm dos presets do Android, com licença Apache 2.0, que pede o aviso de crédito. A largura é escolha nossa, então o som não é idêntico ao do Android.

| Preset | 60 Hz | 230 Hz | 910 Hz | 3,6 kHz | 14 kHz | Pré-ganho |
| --- | --- | --- | --- | --- | --- | --- |
| Clássica | +5 | +3 | −2 | +4 | +4 | −5,4 dB |
| Dance | +6 | 0 | +2 | +4 | +1 | −6,0 dB |
| Folk | +3 | 0 | 0 | +2 | −1 | −3,0 dB |
| Heavy metal | +4 | +1 | +9 | +3 | 0 | −9,5 dB |
| Hip hop | +5 | +3 | 0 | +1 | +3 | −5,4 dB |
| Jazz | +4 | +2 | −2 | +2 | +5 | −5,1 dB |
| Pop | −1 | +2 | +5 | +1 | −2 | −5,4 dB |
| Rock | +5 | +3 | −1 | +3 | +5 | −5,4 dB |

## Ajustes rápidos

Resolvem um pedido simples, como mais grave ou voz mais clara. Vander pediu inspiração nos presets do [limusic](https://github.com/SimoHypers/limusic). Dele vieram só a ideia dos temas e a prévia no botão: a licença GPL 3.0 não permite copiar os valores para um projeto Apache 2.0, então os filtros abaixo são nossos.

| Preset | Para que serve | Filtros | Pré-ganho |
| --- | --- | --- | --- |
| Mais graves | Reforça a batida | LS 120 Hz, +5 dB, Q 0,71 | −5,0 dB |
| Menos graves | Tira o som abafado | LS 120 Hz, −5 dB, Q 0,71 | 0 dB |
| Mais agudos | Mais brilho | HS 6 kHz, +5 dB, Q 0,71 | −5,0 dB |
| Menos agudos | Menos chiado | HS 6 kHz, −5 dB, Q 0,71 | 0 dB |
| Vocais | Voz à frente da música | LS 150 Hz, −3 dB, Q 0,71; PK 2,5 kHz, +4 dB, Q 0,7 | −4,0 dB |
| Quente | Encorpado e macio | LS 200 Hz, +3 dB, Q 0,6; HS 4 kHz, −3 dB, Q 0,6 | −3,0 dB |
| Alto-falantes pequenos | Notebooks e caixas pequenas | HP 90 Hz, Q 0,71; PK 180 Hz, +4 dB, Q 0,9; HS 5 kHz, +2 dB, Q 0,71 | −3,8 dB |
| Eletrônica | Batida forte e brilho | LS 90 Hz, +6 dB, Q 0,71; PK 500 Hz, −2 dB, Q 0,8; HS 8 kHz, +4 dB, Q 0,71 | −6,0 dB |
| Acústica | Violão, voz e piano | PK 200 Hz, +2 dB, Q 0,7; PK 2,5 kHz, +1,5 dB, Q 0,8; HS 9 kHz, +3 dB, Q 0,71 | −3,0 dB |

## Profissionais

LS é prateleira grave, HS é prateleira aguda, PK é sino e HP é passa-altas.

| Preset | Para que serve | Filtros | Pré-ganho | Fonte |
| --- | --- | --- | --- | --- |
| Grave de referência | Fone de som neutro | LS 105 Hz, +6 dB, Q 0,71 | −6,0 dB | Curva Harman 2018 com e sem grave, nos dados do AutoEq |
| Grave contido | Quem prefere menos grave | LS 105 Hz, +4 dB, Q 0,71 | −4,0 dB | Olive, 2022: 21% preferem 2 dB a menos |
| Grave reforçado | Quem prefere mais grave | LS 105 Hz, +10 dB, Q 0,71 | −10,0 dB | Mesma pesquisa: 15% preferem de 4 a 6 dB a mais |
| Sala de referência | Caixas neutras na sala | LS 105 Hz, +6,6 dB, Q 0,71; HS 2,5 kHz, −2,4 dB, Q 0,71 | −6,6 dB | Olive e outros, 2013, por fonte secundária |
| Sala hi-fi 1974 | Caixas, som mais suave | HS 304 Hz, −1,2 dB, Q 0,71; HS 2,9 kHz, −4,7 dB, Q 0,34 | 0 dB | Brüel & Kjær, 1974, por fonte secundária |
| Cinema (curva X) | Conferir mixagem de cinema | HS 3,18 kHz, −3 dB, Q 0,87; HS 11,3 kHz, −10,2 dB, Q 0,52 | 0 dB | SMPTE ST 202, tabela 1 |
| Volume baixo | Ouvir baixo sem perder grave | LS 131 Hz, +11,7 dB, Q 0,35; HS 10,2 kHz, +4,5 dB, Q 0,83 | −10,9 dB | ISO 226, de 80 para 60 phon, tabela de 2003 |
| Voz clara | Aulas, chamadas e podcasts | HP 80 Hz, Q 0,71; PK 200 Hz, −2 dB, Q 1; PK 1,8 kHz, +3 dB, Q 0,8 | −3,0 dB | Região de 1 a 2,5 kHz, a mais importante para entender a fala. Os valores são nossos |

O pré-ganho da tabela é o do cálculo em 48 kHz, arredondado. O código usa o pior caso entre 44,1, 48 e 96 kHz, então o valor real difere em até 0,13 dB.

Os links de todas as fontes estão no [anexo](original-design.md).

## Tom e força [Implementado]

| Controle | O que faz | Faixa na tela |
| --- | --- | --- |
| Graves | Prateleira grave em 120 Hz, Q 0,71 | −12 a +12 dB, passo de 0,5 |
| Médios | Sino em 1 kHz, Q 0,6 | −12 a +12 dB, passo de 0,5 |
| Agudos | Prateleira aguda em 5 kHz, Q 0,71 | −12 a +12 dB, passo de 0,5 |
| Força do preset | Multiplica os ganhos do preset. Não mexe no tom | 0 a 100%, passo de 5 |

A função `afino::build(bandas, mix, ligado)` junta preset, força e tom, e calcula o pré-ganho. Os controles ficam na janela, e cada saída guarda os seus. Ao trocar de preset, o tom volta a zero e a força fica como estava.

A força não altera filtros sem ganho: em 0%, o passa-altas do Voz clara continua. [Em aberto] se deve ser assim.

## Filtros alterados [Implementado]

No modo avançado, a pessoa muda os filtros de qualquer preset. O preset não muda: a lista alterada vale na hora e fica guardada como rascunho daquela saída, até ela salvar, descartar ou escolher outro preset.

Na primeira mudança, a força entra nos ganhos e volta a 100%, para cada número ser o que toca. O som não muda com isso. O tom continua separado e pode virar filtro num botão.

## Regras

- **Nenhum preset usa marca no nome.** O crédito fica na descrição.
- **Curva Harman completa não vira preset,** porque ela é o resultado desejado no ouvido, e a correção depende do modelo do fone. Na primeira versão, a pessoa importa a correção pronta do AutoEq, em texto.
- **A ISO 226 tem edição de 2023,** paga. Os valores mudam um pouco.
