# Motor de áudio

[Decidido]: motor próprio. [Implementado] em `src/core/` e `src/engine/`. O Equalizer APO ficou como plano B, caso o motor próprio falhasse em alcance, som protegido ou remoção. Ele passou nesses três testes, no preset Plano.

## Por que este caminho

| Caminho | Pega o som de tudo? | Problema |
| --- | --- | --- |
| **Efeito próprio (APO)**, escolhido | Sim, em modo compartilhado | Precisa da chave `DisableProtectedAudioDG` ou da assinatura da Microsoft |
| Equalizer APO como motor | Sim | Dois programas para instalar e remover; licença GPL 2.0 |
| Placa de som virtual | Só o que for enviado a ela | Driver assinado, certificado EV e conta de empresa; soma atraso |
| Captura sem driver | Copia, mas não substitui o som | Tocaria o original e o equalizado juntos |

**O que fica de fora:** programas em ASIO ou em modo exclusivo tocam sem equalização.

## Bandas e filtros

| Item | Limite |
| --- | --- |
| Bandas da pessoa | 20 |
| Bandas de tom (graves, médios, agudos) | 3, somadas às 20 |
| Frequência | 20 Hz a 20 kHz |
| Ganho | −24 a +24 dB |
| Q | 0,1 a 10 |
| Pré-ganho | −60 a +12 dB |
| Canais | 1 a 8, com a mesma curva em todos |
| Taxa de amostragem | 8 a 384 kHz |
| Formato | Ponto flutuante de 32 bits, o único que o Windows entrega nesta etapa |

Tipos (`Kind`): sino, prateleira grave, prateleira aguda, passa-altas, passa-baixas e corte estreito (notch).

As fórmulas são do Audio EQ Cookbook, publicado pelo W3C. Com `w = 2π·f/taxa`, `c = cos w`, `al = sen w / (2Q)`, `A = 10^(ganho/40)` e `s = 2·√A·al`, antes de dividir tudo por `a0`:

| Filtro | b0, b1, b2 | a0, a1, a2 |
| --- | --- | --- |
| Sino | 1+al·A, −2c, 1−al·A | 1+al/A, −2c, 1−al/A |
| Prateleira grave | A((A+1)−(A−1)c+s), 2A((A−1)−(A+1)c), A((A+1)−(A−1)c−s) | (A+1)+(A−1)c+s, −2((A−1)+(A+1)c), (A+1)+(A−1)c−s |
| Prateleira aguda | A((A+1)+(A−1)c+s), −2A((A−1)+(A+1)c), A((A+1)+(A−1)c−s) | (A+1)−(A−1)c+s, 2((A−1)−(A+1)c), (A+1)−(A−1)c−s |
| Passa-altas | (1+c)/2, −(1+c), (1+c)/2 | 1+al, −2c, 1−al |
| Passa-baixas | (1−c)/2, 1−c, (1−c)/2 | 1+al, −2c, 1−al |
| Corte estreito | 1, −2c, 1 | 1+al, −2c, 1−al |

- O motor recebe os valores da banda, e não os coeficientes, e calcula na taxa da saída. Se o formato muda, como num fone Bluetooth que entra em chamada, o Windows prepara o motor de novo.
- Banda com ganho zero é ignorada. Banda acima de 49% da taxa sai, menos na prateleira grave e no passa-altas, que são trazidos para esse limite.
- A conta é em `double`, forma direta II transposta. Restos menores que 1e−10 viram zero, para não pesar no silêncio.

## Volume e proteção

1. **Pré-ganho automático:** baixa o volume o quanto a curva sobe. O valor é o pior caso entre 44,1, 48 e 96 kHz.
2. **Pré-ganho manual:** no modo Avançado, a pessoa pode trocar o valor automático pelo dela. Vale para a saída em uso e volta ao automático ao trocar de preset.
3. **Limitador:** segura os picos em 0 dB, sem atraso. A redução é imediata, fica 10 ms e solta em 80 ms. Todos os canais descem juntos, para o som não andar de lado. Ele fica sempre ligado, também com o pré-ganho manual.

## Troca de ajuste sem estalo

Os dois ajustes tocam ao mesmo tempo: o novo roda 20 ms sem ser ouvido e entra em 30 ms, num total de 50 ms. Ligar e desligar leva 20 ms. Se chegarem vários ajustes durante uma troca, só o último vale. Se o motor for desligado no meio de uma troca, ela termina assim que o som original volta.

## Como o Windows carrega o motor

| Item | Valor |
| --- | --- |
| CLSID do efeito | `{5DE68C57-4CDD-49FB-BAF7-BE72DCC82C9B}` |
| Registro da classe | `HKLM\SOFTWARE\Classes\CLSID\{…}\InprocServer32`, `ThreadingModel = Both` |
| Registro do efeito | `HKLM\SOFTWARE\Classes\AudioEngine\AudioProcessingObjects\{…}` |
| Propriedades da saída | `HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\MMDevices\Audio\Render\{GUID}\FxProperties` |
| Efeito na saída | `{d04e05a6-594b-4fb6-a80d-01af5eed7d1d},N`: 5 cada programa, 6 mistura, 7 final. As listas são 13, 14 e 15 |
| Modos | `{d3993a3f-99c2-4402-b5ec-a92a0367664b},N`, com o modo padrão `{C18E2F7E-933D-4965-B7D1-1EEF228D2AF3}` |
| Chave da proteção | `HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Audio`, `DisableProtectedAudioDG = 1` |

A instalação tenta as etapas nesta ordem: final (7/15), mistura (6/14) e cada programa (5/13). Em cada uma, liga o motor, reinicia o som, toca silêncio e confere se o Windows passou som por ele. Se não passou, desfaz e tenta a próxima.

**Efeitos do fabricante continuam:** se a saída usa listas, o motor entra no fim da lista. Se só há valor único e ele está ocupado, a etapa é pulada. Quando existe uma lista, o Windows ignora o valor único da mesma etapa. Isso veio de um relato do projeto Equalizer APO e bate com o que se viu no PC.

A pasta do motor precisa ser legível pelo serviço de áudio. `C:\Program Files` atende.

## Limites conhecidos

- Se a saída tem as listas 13 ou 14 e um efeito único em 7, sem a lista 15, criar a lista 15 poderia esconder o efeito 7. O código copia esse efeito para a lista. O caso só foi visto em teste simulado.
- O nome do efeito no registro ainda é "Afino (teste)", em `src/windows/apo.h`.
- A DLL é só para Windows de 64 bits em Intel ou AMD. Em ARM, o serviço de som não a carrega.

## Assinatura [Em aberto]

Sem assinatura, a chave `DisableProtectedAudioDG` precisa ficar ligada para o computador inteiro, e programas com som protegido podem ficar sem som. Assinar pela Microsoft exige organização registrada e certificado EV: US$ 349 por ano na SSL.com, preço a conferir antes de comprar. Um especialista em drivers afirma que efeitos de uso geral contrariam as regras da Microsoft, então convém perguntar a ela antes de gastar. O Artifact Signing, mais barato, não atende pessoas físicas fora dos Estados Unidos e do Canadá, e o Brasil não está na lista de empresas.
