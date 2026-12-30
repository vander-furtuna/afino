# Afino: documentação

O Afino é um equalizador de som nativo para Windows, leve em memória, para quem só quer um som melhor e para quem ajusta banda por banda. Esta pasta reúne tudo o que foi modelado até 28/12/2026, o que já virou código e o que ainda falta decidir. Ela vale sozinha: não é preciso abrir nenhum link para continuar o projeto.

Os nomes de arquivos e pastas estão em inglês, e os textos, em português.

**Para continuar o desenvolvimento, comece por [12-continuation.md](12-continuation.md).**

## Como ler as marcas

| Marca | Significado |
| --- | --- |
| **[Decidido]** | Vander escolheu ou pediu com as próprias palavras |
| **[Implementado]** | Está no código. O texto diz onde rodou |
| **[Proposta]** | Sugestão do Claude na modelagem. Vander viu, mas não confirmou item por item |
| **[Em aberto]** | Falta decidir ou verificar |

## Índice

| Arquivo | O que tem |
| --- | --- |
| [01-vision-and-decisions.md](01-vision-and-decisions.md) | Objetivo, pedidos e decisões, metas |
| [02-architecture.md](02-architecture.md) | As três peças, como conversam e o que acontece quando algo falha |
| [03-audio-engine.md](03-audio-engine.md) | Filtros e fórmulas, limites, pré-ganho, limitador, troca sem estalo, registro do efeito |
| [04-presets.md](04-presets.md) | Os 26 presets com números e fontes, tom e força |
| [05-features-and-modes.md](05-features-and-modes.md) | Modo simples, modo avançado e a lista de funções por versão |
| [06-screens.md](06-screens.md) | As telas, com imagens, medidas, estados e textos |
| [07-name-icon-and-colors.md](07-name-icon-and-colors.md) | Nome, ícone Aurora, cores de personalização do Windows |
| [08-tray.md](08-tray.md) | Ícone, painel, menu, atalho e início com o Windows |
| [09-install-and-uninstall.md](09-install-and-uninstall.md) | Instalar, reparar, atualizar e desinstalar sem deixar restos |
| [10-data-and-formats.md](10-data-and-formats.md) | Preset em JSON, preferências, importação de texto, memória dividida |
| [11-tests-and-results.md](11-tests-and-results.md) | O que passou, onde, com números, e o que falta testar |
| [12-continuation.md](12-continuation.md) | Estado de cada parte, como compilar, problemas conhecidos, próximos passos |
| [13-open-questions.md](13-open-questions.md) | Perguntas em aberto, com opções, sem decidir por Vander |
| [14-risks.md](14-risks.md) | Riscos e como tratar |
| [15-compatibility-tests.md](15-compatibility-tests.md) | Roteiro para testar em outros computadores, e os resultados |
| [16-code-signing.md](16-code-signing.md) | Assinatura gratuita: dúvidas, passos e a mensagem para a SignPath |
| [adr](adr/README.md) | Decisões de arquitetura, com os motivos |
| [original-design.md](original-design.md) | O documento de modelagem, com todas as fontes |

Pastas de apoio:

- `images/`: as telas em PNG, no claro e no escuro.
- `screen-sources/`: o HTML de cada tela, com cores, medidas e textos exatos. Não abre pronto no navegador, porque depende de um script que não está aqui. Serve para consulta.
- `icon/`: o ícone Aurora em `.ico`, PNG e SVG, e o script que o desenha.

## Estado em uma tabela

| Etapa | Situação |
| --- | --- |
| 1. Protótipo do motor | Pronto. Ouvido no PC de Vander |
| 2. Motor completo | Pronto e na `main`. Ouvido no Windows, com troca de presets |
| 3. Bandeja e instalador | Pronto. Instalou, funcionou e saiu sem restos no PC de Vander |
| 4. Janela, modo simples e presets | Pronto. Vander ouviu todos os presets |
| 5. Modo avançado | Pronto. Filtros, 10 faixas, importar, exportar, pré-ganho manual e medidores |
| 6. Versão de teste em outros computadores | O [roteiro](15-compatibility-tests.md) está pronto. Falta testar |
