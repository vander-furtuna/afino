# Testes e resultados

## No PC de Vander, em 28/12/2026

Windows com fones Realtek, saída padrão. O computador tem o Equalizer APO 1.4.2, e `DisableProtectedAudioDG` já valia 1 antes do Afino.

| Teste | Resultado |
| --- | --- |
| Protótipo 1 | Instalou e saiu limpo, mas ele não notou diferença no som |
| Protótipo 2, com som abafado | "agora sim notei a diferença!". Tocou com streaming de música, na etapa final, junto dos efeitos da Realtek |
| Motor completo, `testar` | Passou: 17 presets, 204 medidas, maior erro de 0,000 dB |
| Motor completo, `medir 600` | 605,0 s de 605,0 s pelo motor, sem recusas |
| Processador | 0,038% de um núcleo só no motor. Bloco mais lento: 0,16 ms |
| Memória do `audiodg` | 65,4 MB no início, 64,7 MB no fim |
| Vídeo por assinatura e jogo | "Os dois tiveram som" |
| `remover` | Nada do Afino ficou |

**O motor completo só tocou no preset Plano,** que não tem filtro. Filtros, limitador e trocas ainda não foram ouvidos num Windows com música.

Saídas vistas pelo `listar`: Epson, alto-falantes Realtek, monitor pela NVIDIA e fones Realtek. Todas podem receber o motor; as duas da Realtek, junto dos efeitos do fabricante.

### A propriedade que muda sozinha

Na comparação de antes e depois aparece `{00123682-6AD4-4737-98CC-6092E12453CC},0`, nos fones. Ela já mudou de valor sem o Afino instalado, e o motor não a escreve. A causa provável é o driver Realtek ou o DTS, sem confirmação. Ela aparece também na subchave `Volatile`, que é temporária: no teste do instalador, sumiu dali, e o valor permanente ficou igual. **Não conte essa diferença como resto do Afino.**

O valor `{c4f6b0fa-…},3` também muda: é o horário do serviço de som.

### Versão compilada com o MSVC, no mesmo dia

Nos fones Realtek, com o código do pull request 2. O que depende de ouvir e olhar é relato de Vander.

| Teste | Resultado |
| --- | --- |
| Motor: instalar, trocar presets com música e remover | "Tudo ocorreu como esperado" |
| Foto antes e depois do motor | Idênticas |
| Instalador e bandeja: painel, presets, comparar, menu, atalho, encerrar o processo e abrir de novo | Todos os itens passaram |
| Desinstalar pelo Windows, apagando as preferências | Foto idêntica à de antes. Sem pasta, atalho, preferências ou chaves do Afino |

**Não entrou neste teste:** iniciar com o Windows, tema, cor de destaque e escala da tela, memória da bandeja, outras saídas e uma saída sem `FxProperties`.

### Aviso, ícone novo e memória da bandeja, no mesmo dia

Nos fones Realtek, com os pull requests 3 e 4 juntos.

| Teste | Resultado |
| --- | --- |
| Aviso do Equalizer APO na tela do instalador | Apareceu inteiro, segundo Vander |
| Ícone na barra, em 16 pixels, no tema escuro | "Ficou perfeito" |
| Memória da bandeja, parada por 47 s | 2,4 MB só dela. 20,9 MB com as partes divididas com outros programas |
| Depois de abrir e fechar o painel dez vezes | 2,5 MB só dela, e 21,3 MB no total. Sem sinal de vazamento |
| Processador da bandeja | Cerca de 0,5 s em 5 minutos, com o uso do painel. Parada, abaixo do que dá para medir |
| Desinstalar, apagando as preferências | Sem pasta, atalho, preferências ou chaves do Afino. As fotos diferem só na propriedade que muda sozinha |

O número comparável com o Gerenciador de Tarefas é o de 2,4 MB. **Não entrou neste teste:** a memória depois de horas, e uma recusa real no modo silencioso.

### Comparação, atalho e uso por horas, no mesmo dia

Nos fones Realtek, com o pull request 6. O que depende de ouvir e olhar é relato de Vander: "tudo funcionando perfeitamente".

| Teste | Resultado |
| --- | --- |
| "Segure para comparar" no preset Volume baixo | Sem salto de volume nem estalo |
| Ctrl + Alt + F9, e ° com AltGr + E | Os dois funcionam |
| Iniciar com o Windows, depois de reiniciar o PC | A bandeja abriu sozinha, com `/bandeja` |
| Tema claro, outra cor de destaque e escala da tela em 125% e 150% | Passaram |
| Memória depois de 2 h 42 min | 1,7 MB só dela, e 20,3 MB no total |
| Processador da bandeja nesse tempo | 1,1 s |
| Falhas do Afino ou do serviço de som no registro de eventos | Nenhuma |

## Fone Bluetooth, em 29/12/2026

No PC de Vander, num JBL Tune 780NC pelo driver "Smart Sound para áudio Bluetooth" da Intel. O motor ficou na etapa da mistura dos programas.

| Teste | Resultado |
| --- | --- |
| Trocar de preset com música | O som muda |
| Desligar e ligar o fone | O motor continua ativo |
| Reiniciar o computador | O motor continua ativo |
| Entrar e sair de uma chamada | O motor continua ativo |
| Fones Realtek depois de adicionar o JBL | Continuam funcionando |
| Remover o JBL | O som volta ao normal |

## Fora do Windows

| Teste | O que confere | Resultado |
| --- | --- | --- |
| `tests/conformance/sound.py` | Filtros contra o SciPy | Diferença de 5,9e−08 |
| | Curva dos presets | Erro de 0,0008 dB |
| | Topo depois do pré-ganho | 0,000 dB |
| | Limitador | Pico máximo de 1,0000 |
| | 54 trocas de ajuste | Ruído de −87 dB; num corte seco seria −22 dB |
| | 817 ajustes aleatórios, escrita e leitura ao mesmo tempo, importação | Passaram |
| | Custo em estéreo, na máquina de teste | 0,23% de um núcleo com 3 bandas e 1,17% com 23, acima da meta de 1% no caso extremo |
| `tests/unit/engine_outputs_test.cpp` | 8.798 instalações simuladas: uma saída, três saídas, etapas trocadas, driver que reescreve a saída, reparo e remoção | Todas voltaram ao que era |

## Suíte automática, em 28/12/2026

`scripts/build.ps1`, no PC de Vander, com o MSVC: 30 testes em `dev` e em `release`, e 29 com o AddressSanitizer, que não roda o de conformidade. Todos passaram. As mesmas 8.798 instalações simuladas agora rodam sobre o código de verdade.

Um teste novo interrompe a instalação depois de cada gravação no registro. Ele encontrou um valor que ficava para trás, já corrigido.

## No Wine, uma passada rápida

O Wine imita o Windows no Linux e não carrega efeitos de áudio. Serve para ver se os programas abrem, não para aprovar.

| Teste | Resultado |
| --- | --- |
| `afino-teste testar` | Passou. Confirmou também que o som original volta quando o app para de avisar que está vivo |
| Painel da bandeja | Abre, mostra a saída, a curva e o preset guardado |
| Instalar, com o som simulado | Gravou arquivos, registro e entrada em Aplicativos |
| **Desinstalar, com o som simulado** | **Falhou:** "Não consegui soltar o motor de todas as saídas" |
| **Saída recusada numa instalação que já existe** | **Terminou com código de sucesso** no modo silencioso |

## O que falta testar

1. Bandeja: alto contraste, e a grade de presets em outras escalas da tela. Janela: tema claro, Narrador e outras escalas. Instalador: outras saídas.
2. Atraso e curva por gravação: tocar uma varredura e gravar a saída, com e sem o motor.
3. Memória e processador com um preset com filtros, por 10 minutos.
4. Fones Bluetooth de outras marcas e com outros drivers.
5. Atualização do driver, com aviso e reparo.
6. Suspensão, troca de usuário e desligamento.
7. Outros computadores, placas de som e jogos. O roteiro está em [15-compatibility-tests.md](15-compatibility-tests.md).
8. A janela num Windows que nunca teve o Windows App Runtime. O teste automático confere que ela não carrega nada dele, mas o computador de Vander o tem. Os arquivos da janela também não pedem o Visual C++ Redistributable, conferido em 30/12/2026.

## Defeito encontrado ao ouvir, em 29/12/2026

Trocar de preset não mudava o som. A memória do motor mostrava o ajuste certo e ligado, mas a energia da saída era igual à da entrada. Desligar leva 20 ms e trocar de curva leva 50 ms. Ao fechar, a bandeja pedia as duas coisas juntas, e a troca nunca terminava. Um teste repete esse caso, e outro manda ajustes em ordem aleatória e confere se o último toca.

## Como comparar antes e depois

No Terminal como administrador, na pasta do `afino-teste.exe`:

```powershell
.\afino-teste foto antes.txt
# instalar, usar e desinstalar
.\afino-teste foto depois.txt
fc.exe antes.txt depois.txt
```

A foto cobre registro do efeito, propriedades de todas as saídas, chaves e pasta do app. O atalho do menu Iniciar e `%APPDATA%\Afino` precisam ser conferidos à mão.

## Memória da janela, em 29/12/2026

Numa demonstração separada, com poucas medidas de cada. O primeiro número é a memória só dela, e o segundo é o total, com as partes divididas com o Windows.

| Momento | Memória |
| --- | --- |
| Ao abrir | 37 MB e 109 MB |
| Depois de abrir as quatro telas | 48 MB e 126 MB |
| Depois de abrir também uma lista de presets | 52 MB e 136 MB |

A meta é até 120 MB no total. **Ela é cumprida ao abrir, mas não depois de visitar todas as telas.** Quase tudo é do próprio WinUI: tirar as configurações ou o fundo translúcido quase não mudou a memória ao abrir.

Três formas de montar as telas, trocando 45 vezes entre o Equalizador e as Configurações:

| Forma | Depois das trocas |
| --- | --- |
| Todas montadas ao abrir | 41 MB e 118 MB, estável |
| Descartar a tela ao sair | 45 MB e 126 MB, ainda subindo devagar |
| Montar na primeira visita e guardar, a escolhida | 43 MB e 119 MB, estável |

A última empata com a primeira e evita pagar pelas telas que a pessoa não abre. Na tela de presets, descartar chegou a 56 MB e 135 MB depois de 120 trocas, e guardar parou em 48 MB e 126 MB. Ao fechar a janela, toda essa memória volta para o Windows.

## Etapas 3 e 4 encerradas, em 29/12/2026

Vander informou que ouviu todos os presets com música e que os testes que faltavam na etapa 3 já foram verificados: a recusa real no modo silencioso e uma saída sem efeitos do fabricante. São relatos dele, sem registro em arquivo.

## Modo avançado, em 29/12/2026

| Teste | Resultado |
| --- | --- |
| Primeira mudança nos 26 presets, com três combinações de tom e força | A curva e o volume não mudam |
| Janela de verdade com uma bandeja de teste | Cria um filtro, digita o ganho e desfaz |
| Demonstração separada, com a bandeja de verdade e sem mexer no som | Arrastar, desmarcar, trocar de preset, desfazer e salvar |
| Memória com o modo avançado aberto | 47 MB só dela e 127 MB no total |
| Memória depois de 36 trocas entre Simples e Avançado | 50 MB e 129 MB, estável |

Na demonstração, o arrasto foi simulado por dentro do programa. Depois, Vander fez no PC os 7 testes do PR 16, com o mouse de verdade, a roda e os dois cliques, e todos passaram.

## Modo Faixas, em 29/12/2026

Quanto as 10 faixas se afastam de cada preset, no pior ponto entre 30 Hz e 16 kHz:

| Presets | Maior diferença |
| --- | --- |
| 21 dos 26 | Até 0,9 dB |
| Clássica, Jazz e Rock | De 1,1 a 1,4 dB, perto de 13 kHz |
| Voz clara e Alto-falantes pequenos, sem guardar o corte de graves | 7,6 e 9,2 dB, em 30 Hz |

Por isso o corte continua tocando ao lado das faixas. Com ele, todos os presets ficam abaixo de 1,6 dB no teste automático, também com tom e força alterados. Copiar a altura da curva em cada frequência, sem calcular, dava até 4,7 dB nos outros 24.

| Teste | Resultado |
| --- | --- |
| Janela de verdade com uma bandeja de teste | Move uma faixa e desfaz, e o preset volta como era |
| Demonstração separada, sem mexer no som | Mover, desfazer, refazer, zerar, salvar e ver no Avançado |
| Memória com o modo Faixas aberto | 45 MB só dela e 123 MB no total |
| Memória depois de 24 voltas pelos três modos | 56 MB e 135 MB, estável, acima da meta de 120 MB |

Depois, Vander fez no PC os 7 testes do PR 17, com música, e todos passaram.

## Pré-ganho manual, medidores e ícone sem borda, em 30/12/2026

Vander fez no PC os 5 testes do PR 24, com música, e os 2 do PR 25. Todos passaram.
