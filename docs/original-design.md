# Anexo: modelagem original

> Cópia do documento de modelagem de 28/12/2026, com as fontes; só saiu uma frase pessoal. É o registro histórico: onde ele diverge dos outros arquivos desta pasta, valem os outros. "Decidido por você" fala com Vander.

2026-12-28 · Vander

O Afino usa um motor próprio: um efeito de áudio que roda dentro do serviço de som do Windows, sem driver e sem placa de som virtual. A janela em WinUI 3 abre só quando você precisa e sai da memória ao fechar. Quem mantém o equalizador ligado é um programa pequeno na bandeja.

As telas estão em [telas](06-screens.md), no claro e no escuro. O modo simples já responde: mexa nos controles para ver a curva mudar.

## Decisões

| Decisão | Opções | Minha sugestão |
| --- | --- | --- |
| Motor de áudio | Próprio, ou usar o Equalizer APO por baixo | Decidido por você: próprio. O Equalizer APO fica como plano B se o protótipo não passar nos testes |
| Assinatura do motor | Sem assinatura, com uma proteção do Windows desligada, ou assinado pela Microsoft | Sem assinatura na primeira versão, com aviso claro na instalação. Investigar a assinatura antes de vender ou distribuir em larga escala |
| Versão do Windows | Só o 11, ou 10 e 11 | Só o 11 no começo, para testar metade das combinações |

A segunda decisão pesa mais do que parece. O Windows só carrega um efeito sem assinatura depois que a chave `DisableProtectedAudioDG` é ligada no registro, para o computador inteiro. O Equalizer APO [faz o mesmo](https://sourceforge.net/p/equalizerapo/wiki/Developer%20documentation/), e avisa que programas que exigem um caminho de áudio protegido podem mudar de comportamento ou ficar sem som.

## Motor de áudio

O motor próprio é o único caminho que junta som do sistema inteiro, nenhum dispositivo extra e uma desinstalação controlada por nós.

| Caminho | O que pega | Atraso | Assinatura | Desinstalação | Licença |
| --- | --- | --- | --- | --- | --- |
| **Efeito próprio (APO)**, recomendado | Todo o som em modo compartilhado | Nenhum bloco extra; os filtros agem amostra a amostra (inferência) | Exige a chave do registro, ou assinatura da Microsoft | Nossa, do começo ao fim | Sua |
| **Equalizer APO** como motor | O mesmo | O projeto diz “muito baixo”, sem medida | Usa a mesma chave | Dois programas para instalar e remover | GPL 2.0 |
| **Placa de som virtual** com driver | O que for enviado a ela | Soma mais uma passagem: 10 ms ou mais (estimativa) | Obrigatória, com certificado EV e conta de empresa | Driver e saída padrão para restaurar | Sua, partindo da amostra da Microsoft (MS-PL) |
| **Captura e reprodução** sem driver | O som original continua tocando junto | Igual ao anterior | Não precisa | Fácil | Sua |

A captura sem driver sai da disputa: ela [copia o som dos programas](https://learn.microsoft.com/en-us/samples/microsoft/windows-classic-samples/applicationloopbackaudio-sample/), mas não substitui o que já está saindo. Sem uma segunda saída para esconder o original, você ouviria os dois.

O efeito entra na [etapa final da saída](https://learn.microsoft.com/en-sg/WINDOWS-HARDWARE/DRIVERS/audio/audio-processing-object-architecture), que a Microsoft descreve como sempre aplicada, até a fluxos “raw”. O projeto aberto [FluidEQ](https://github.com/StartSWest/FluidEQ) já funciona assim, sem driver e sem reiniciar o computador.

### O que você perde com o motor próprio

- **Alcance:** programas em ASIO ou em modo exclusivo tocam sem equalização. Vale também para o Equalizer APO.
- **Apoio oficial:** a Microsoft prevê que cada efeito venha no pacote do driver do dispositivo. Anexar um efeito a qualquer saída [funciona, mas não é suportado](https://github.com/dechamps/apo).
- **Estabilidade do anexo:** uma atualização do driver de som pode remover o efeito. O app detecta e oferece o reparo.
- **Uma parte em C++:** o motor não pode ser em C#, porque roda em tempo real dentro do serviço de som.

### Assinatura e custo

Para a Microsoft assinar, é preciso [registrar uma organização e ter um certificado EV](https://learn.microsoft.com/en-ca/windows-hardware/drivers/dashboard/hardware-program-register). Na SSL.com ele custa [US$ 349 por um ano](https://www.ssl.com/products/software-integrity/code-signing/ev/), mais o token ou a nuvem que guarda a chave.

Pagar não garante a assinatura. Um [especialista em drivers](https://community.osr.com/t/apo-signing-and-installation/55812) afirma que efeitos de uso geral contrariam as regras da Microsoft. Convém perguntar a ela antes de gastar.

O serviço mais barato, o Artifact Signing, [não atende](https://learn.microsoft.com/azure/artifact-signing/quickstart) pessoas físicas fora dos Estados Unidos e do Canadá, e o Brasil não está na lista de empresas. Sem assinatura no instalador, o SmartScreen pode mostrar um aviso.

## Arquitetura

São três peças separadas, para que a parte pesada não fique aberta.

*(O desenho das três peças está em [arquitetura](02-architecture.md).)*

- **Se a bandeja cair ou for encerrada,** o motor percebe e passa o som original, sem travar.
- **Se o motor receber um valor inválido,** ele ignora e mantém o último ajuste bom.
- **Ao trocar de ajuste,** o motor faz uma transição curta para não estalar.

### Memória: metas, ainda não medidas

| Situação | Meta | Referência publicada |
| --- | --- | --- |
| Janela fechada, equalizador ligado | Até 10 MB na bandeja, mais os filtros no serviço de som | Não achei medida comparável |
| Janela aberta | Até 120 MB | [155 MB em repouso](https://www.ctco.blog/posts/winui-vs-wpf-2026-practical-comparison/) num app WinUI 3 de porte médio |
| Processador, tocando música | Até 1% de um núcleo | Não achei medida comparável |

O WinUI 3 tem um vazamento conhecido ao redimensionar a janela: [138,7 MB a mais num teste](https://www.windowslatest.com/2026/12/23/microsoft-confirms-winui-bugs-as-windows-11s-native-apps-can-eat-more-ram-when-you-resize-them-and-its-now-fixing-them/). A correção entrou no código em 22 de dezembro e ainda não achei a versão que a traz. Encerrar a janela ao fechar também devolve essa memória.

## Funções

Os modos simples e avançado mostram a mesma curva, então ninguém perde o ajuste ao trocar de modo.

- **Simples:** escolher um preset e mexer em graves, médios, agudos e força do preset. Sem hertz nem Q na tela.
- **Avançado:** arrastar pontos na curva ou digitar valores numa tabela de bandas. Os controles de tom do modo simples entram na tabela como três bandas fixas quando não estão em zero.

| Função | Primeira versão | Depois |
| --- | --- | --- |
| Bandas | Até 20, de 20 Hz a 20 kHz, ganho de −24 a +24 dB, Q de 0,1 a 10 | Gráfico de 31 bandas |
| Filtros | Sino, prateleira grave e aguda, passa-altas, passa-baixas, corte estreito | Convolução e fase linear |
| Canais | Esquerdo e direito juntos | Ajuste separado, balanço, 5.1 e 7.1 |
| Proteção | Pré-ganho automático, manual e limitador de picos | Volume percebido igualado |
| Dispositivos | Um ajuste por saída, aplicado ao conectar | Microfone, regras por programa |
| Comparação | Segurar para ouvir sem efeito | Comparar dois presets, A e B |
| Presets | Criar, duplicar, renomear, importar e exportar | Busca de correção por modelo de fone |
| Acesso | Teclado, leitor de tela, contraste alto, português | Inglês e outros idiomas |

As fórmulas dos filtros são as do [Audio EQ Cookbook](https://www.w3.org/TR/audio-eq-cookbook), publicado pelo W3C.

## Presets de fábrica

São 17 presets: o Plano, 8 tradicionais e 8 profissionais. Presets de fábrica não podem ser alterados; ao duplicar, a cópia é sua.

### Tradicionais

Os ganhos vêm dos [presets do Android](https://android.googlesource.com/platform/frameworks/av/+/main/media/libeffects/lvm/wrapper/Bundle/EffectBundle.h), com licença Apache 2.0, que permite o uso com o aviso de crédito. A largura das bandas (Q 0,7) é escolha nossa, então o som não será idêntico ao do Android.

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

### Profissionais

LS é prateleira grave, HS é prateleira aguda, PK é sino e HP é passa-altas. Os filtros foram calculados para seguir a curva da fonte.

| Preset | Para que serve | Filtros | Pré-ganho | Fonte |
| --- | --- | --- | --- | --- |
| Grave de referência | Fone de som neutro | LS 105 Hz, +6 dB, Q 0,71 | −6,0 dB | Curva Harman 2018 com e sem grave, nos [dados do AutoEq](https://github.com/jaakkopasanen/AutoEq/tree/master/targets) |
| Grave contido | Quem prefere menos grave | LS 105 Hz, +4 dB, Q 0,71 | −4,0 dB | [Olive, 2022](https://acousticstoday.org/wp-content/uploads/2022/03/The-Perception-and-Measurement-of-Headphone-Sound-Quality-What-Do-Listeners-Prefer-Sean-E.-Olive.pdf): 21% preferem 2 dB a menos |
| Grave reforçado | Quem prefere mais grave | LS 105 Hz, +10 dB, Q 0,71 | −10,0 dB | Mesma pesquisa: 15% preferem de 4 a 6 dB a mais |
| Sala de referência | Caixas neutras na sala | LS 105 Hz, +6,6 dB; HS 2,5 kHz, −2,4 dB; Q 0,71 | −6,6 dB | Olive e outros, 2013, [citado aqui](https://archimago.blogspot.com/2026/07/room-target-curves-then-now-and-options.html) |
| Sala hi-fi 1974 | Caixas, som mais suave | HS 304 Hz, −1,2 dB, Q 0,71; HS 2,9 kHz, −4,7 dB, Q 0,34 | 0 dB | Brüel & Kjær, 1974, pela mesma página |
| Cinema (curva X) | Conferir mixagem de cinema | HS 3,18 kHz, −3 dB, Q 0,87; HS 11,3 kHz, −10,2 dB, Q 0,52 | 0 dB | [SMPTE ST 202](https://pub.smpte.org/pub/st202/st0202-2010.pdf), tabela 1 |
| Volume baixo | Ouvir baixo sem perder grave | LS 131 Hz, +11,7 dB, Q 0,35; HS 10,2 kHz, +4,5 dB, Q 0,83 | −10,9 dB | ISO 226, de 80 para 60 phon, com a [tabela de 2003](https://pythonhosted.org/audiolazy/_modules/audiolazy/lazy_auditory.html) |
| Voz clara | Aulas, chamadas e podcasts | HP 80 Hz; PK 200 Hz, −2 dB, Q 1; PK 1,8 kHz, +3 dB, Q 0,8 | −3,0 dB | Região de 1 a 2,5 kHz, a [mais importante para entender a fala](https://pmc.ncbi.nlm.nih.gov/articles/PMC3548885); os valores são nossos |

- **Curva Harman completa:** não vira um preset único, porque ela é o resultado desejado no ouvido. A correção depende do modelo do fone. Na primeira versão, você importa a correção pronta do [AutoEq](https://autoeq.app) em texto.
- **Nomes:** nenhum preset usa marca no nome. O crédito fica na descrição.
- **O que não li na origem:** os documentos de Olive (2013) e da Brüel & Kjær, que vêm de uma fonte secundária. A ISO 226 tem edição de 2023, paga, e os valores mudam um pouco.
- **Ouvido:** os números foram calculados, ninguém ouviu ainda. A escuta entra na etapa 4.

## Nome, ícone e cores

O app se chama Afino. O nome vem de afinar e de ter afinidade: o som do seu jeito. O registro da marca e o domínio ainda não foram conferidos.

- **Ícone do app:** um diapasão em duas fitas que se encaixam, com volume e degradês, no estilo dos ícones novos da Microsoft. A cor é fixa. Até 24 px, ele fica reto e mais grosso para continuar legível.
- **Ícone da bandeja:** o mesmo diapasão em traço, na cor da barra de tarefas.
- **Cor de destaque:** botões, curva e chaves usam a cor escolhida em Personalização, com os [tons que o Windows já calcula](https://learn.microsoft.com/en-us/windows/apps/develop/ui/theming) para o claro e o escuro.
- **Tema:** o app acompanha o claro, o escuro e o alto contraste do Windows, sem ajuste próprio.

## Ligar, iniciar e desinstalar

Uma regra só: o equalizador funciona enquanto o ícone está na bandeja. Sair pelo ícone devolve o som original.

| Onde | O que faz |
| --- | --- |
| Janela | Chave “Ligado” sempre visível, em todas as telas |
| Bandeja, clique esquerdo | Ligar, desligar, trocar de preset, segurar para comparar |
| Bandeja, clique direito | Desligar, abrir janela, configurações, sair |
| Atalho | Ctrl + Alt + E, que você pode trocar |
| Início com o Windows | Opcional, desligado até você escolher. Abre só a bandeja |

O início usa a [chave Run do usuário](https://learn.microsoft.com/windows/win32/setupapi/run-and-runonce-registry-keys), sem administrador e sem tarefa agendada. O Windows não garante a rapidez, então o ajuste pode entrar alguns segundos depois do login.

### Instalação e desinstalação

A escolha é um instalador clássico. O MSIX não serve, porque [não aceita](https://learn.microsoft.com/windows/msix/desktop/desktop-to-uwp-prepare) mudanças no registro da máquina nem módulos carregados por outros processos, e o motor precisa dos dois. O Inno Setup é [grátis para uso não comercial](https://jrsoftware.org/isorder.php).

A permissão de administrador aparece ao instalar, reparar, atualizar o motor, incluir uma saída nova e desinstalar. No dia a dia, nunca.

| O que é instalado | Onde | Como sai |
| --- | --- | --- |
| Janela, bandeja e motor | Pasta própria em Arquivos de Programas | Arquivos e pasta apagados |
| Registro do efeito | Registro da máquina | Chaves removidas |
| Anexo a cada saída | Propriedades de efeito da saída | Volta ao valor guardado antes da instalação |
| Chave `DisableProtectedAudioDG` | Registro da máquina | Volta ao valor anterior, se nenhum outro efeito depender dela |
| Presets e ajustes | Pasta do usuário | Você escolhe: guardar ou apagar |
| Início com o Windows | Registro do usuário | Removido |

Instalar e desinstalar reiniciam o serviço de som, com alguns segundos de silêncio, sem reiniciar o computador. O teste de aceite compara o registro e as pastas antes e depois: a diferença tem que ser zero.

## Modelo de dados

Cada preset é um arquivo JSON legível, fácil de copiar e compartilhar.

```json
{
  "versao": 1,
  "id": "b7c1",
  "nome": "Meu fone Bluetooth",
  "origem": "usuario",
  "baseadoEm": "grave-de-referencia",
  "preGanho": { "modo": "auto", "valorDb": 0 },
  "bandas": [
    { "ativa": true, "tipo": "prateleiraGrave", "hz": 105, "ganhoDb": 6, "q": 0.71 },
    { "ativa": true, "tipo": "sino", "hz": 3200, "ganhoDb": -2.5, "q": 2 }
  ]
}
```

- **Saída:** identificador do Windows, nome, preset, tom (graves, médios, agudos), força e ligado ou não.
- **Ajustes:** início com o Windows, atalho, tema, comportamento ao fechar e limitador.
- **Estado do motor:** só os valores das bandas, em tamanho fixo e com limites conferidos. O motor calcula os filtros na taxa de cada saída. O motor nunca lê o JSON.
- **Importar e exportar:** JSON próprio e o texto paramétrico usado pelo Equalizer APO e pelo AutoEq.

Quando o driver é reinstalado, o Windows pode [mudar o identificador da saída](https://github.com/dechamps/apo). O app compara nome e tipo e pergunta antes de reaproveitar o ajuste.

## Riscos

| Risco | O que pode acontecer | Como tratar |
| --- | --- | --- |
| Falha no motor | O som do computador inteiro para. O Windows [desativa os efeitos](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/implementing-audio-processing-objects) após 10 falhas | Motor mínimo, sem alocar memória ao tocar, com testes automáticos |
| Áudio protegido | Alguns programas podem mudar de comportamento ou ficar sem som | Testar os serviços de vídeo que você usa e explicar na instalação |
| Jogos com anti-cheat | Um jogo pode recusar o efeito. Não achei posição oficial de nenhum fabricante, a favor ou contra | Testar caso a caso, sem prometer compatibilidade. O Vanguard [indica o arquivo](https://support.riotgames.com/en-us/valorant/performance/van-incompatible-software) quando bloqueia algo |
| Atualização do Windows ou do driver | O efeito sai de uma saída | Detectar, avisar na bandeja e reparar com um clique |
| Efeitos do fabricante | Conflito com Realtek, Dolby e parecidos | Guardar e manter o efeito original em cadeia quando houver |
| Outro equalizador instalado | Dois ajustes somados | Detectar o Equalizer APO e avisar antes de instalar |
| Bluetooth em chamada | O fone muda de perfil e de taxa de amostragem | Recalcular os filtros a cada formato novo |

## Etapas

O protótipo vem primeiro, porque ele decide se o motor próprio continua.

1. **Protótipo do motor:** um filtro fixo, instalar e remover por linha de comando, sem janela.
2. **Motor completo:** todos os filtros, pré-ganho, limitador e transição sem estalos. Código pronto em 28 de dezembro. Rodou no Windows com o preset Plano; falta ouvir os outros presets com música.
3. **Bandeja e instalador:** ligar, desligar, atalho, início com o Windows, reparo e desinstalação.
4. **Janela, modo simples e presets:** as telas claras e escuras, com escuta dos 17 presets.
5. **Modo avançado:** curva com pontos, tabela, importar e exportar.
6. **Versão de teste:** outros computadores, placas de som e jogos.

### O protótipo passa se

| Teste | Como medir | Aprovado quando |
| --- | --- | --- |
| Pega o som do sistema | Tocar no navegador, no Spotify e em um jogo | O filtro é audível nos três |
| Curva correta | Tocar uma varredura e gravar a saída | Erro de até 0,5 dB de 20 Hz a 20 kHz |
| Atraso | Gravar a saída com e sem o efeito | Diferença abaixo de 1 ms |
| Memória e processador | Ler `audiodg.exe` por 10 minutos, com e sem o efeito | Até 5 MB e 1% de um núcleo a mais |
| Som protegido | Tocar um vídeo de serviço de assinatura | O som sai normalmente |
| Remoção | Comparar registro e pastas antes e depois | Nenhuma diferença |

### Resultado em 28 de dezembro de 2026

O motor funcionou no seu PC, nos fones Realtek, na etapa final da saída e junto dos efeitos do fabricante. Você ouviu a diferença com a versão 2 do protótipo.

| Teste | Situação |
| --- | --- |
| Pega o som do sistema | Passou com streaming de música: em 5 segundos, os 5 passaram pelo motor. Um jogo também teve som |
| Curva correta | A conta dos filtros bateu no teste sem instalar. Falta gravar a saída |
| Atraso | Falta medir |
| Memória e processador | Na versão 1, 3 MB a mais. No motor completo, 10 minutos no preset Plano: 0,038% de um núcleo e memória estável. Falta medir com filtros |
| Som protegido | Passou: um vídeo de serviço de assinatura teve som |
| Remoção | Passou: nada do Afino ficou. Uma propriedade dos fones varia sozinha entre as medidas, e o motor não escreve nela |

Os limites são metas nossas. Se falhar em alcance, som protegido ou remoção, o plano B é usar o Equalizer APO como motor e manter o resto do projeto.

Os testes rodam no seu PC, por sua escolha. Cada versão mexe no serviço de som, então o protótipo sai no fim de cada teste.

## Fontes

Estas se somam às que já aparecem nos trechos acima. Algumas foram lidas em cópias guardadas entre outubro e dezembro de 2026, então confira o preço do certificado antes de comprar.

- [Equalizer APO: licença, limites e versão 1.4.2](https://www.sourceforge.net/projects/equalizerapo)
- [Microsoft: requisitos de assinatura de drivers](https://learn.microsoft.com/en-ca/windows-hardware/drivers/dashboard/code-signing-reqs)
- [Microsoft: áudio de baixa latência](https://learn.microsoft.com/en-sg/WINDOWS-HARDWARE/DRIVERS/audio/low-latency-audio)
- [Microsoft: amostra SysVAD de placa de som virtual](https://learn.microsoft.com/en-us/samples/microsoft/windows-driver-samples/sysvad-virtual-audio-device-driver-sample)
- [Engenheiro da Microsoft: efeitos precisam de assinatura](https://github.com/microsoft/Windows-driver-samples/issues/1242)
- [Equalizer APO e anti-cheat, página independente](https://equalizer-apo.app/download/is-equalizer-apo-safe/)
