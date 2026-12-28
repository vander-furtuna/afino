# Afino: documentação

O Afino é um equalizador de som nativo para Windows, leve em memória, para quem só quer um som melhor e para quem ajusta banda por banda. Esta pasta reúne tudo o que foi modelado até 28/12/2026, o que já virou código e o que ainda falta decidir. Ela vale sozinha: não é preciso abrir nenhum link para continuar o projeto.

**Para continuar o desenvolvimento, comece por [12-continuacao.md](12-continuacao.md).**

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
| [01-visao-e-decisoes.md](01-visao-e-decisoes.md) | Objetivo, pedidos e decisões, metas |
| [02-arquitetura.md](02-arquitetura.md) | As três peças, como conversam e o que acontece quando algo falha |
| [03-motor-de-audio.md](03-motor-de-audio.md) | Filtros e fórmulas, limites, pré-ganho, limitador, troca sem estalo, registro do efeito |
| [04-presets.md](04-presets.md) | Os 17 presets com números e fontes, tom e força |
| [05-funcoes-e-modos.md](05-funcoes-e-modos.md) | Modo simples, modo avançado e a lista de funções por versão |
| [06-telas.md](06-telas.md) | As telas, com imagens, medidas, estados e textos |
| [07-nome-icone-e-cores.md](07-nome-icone-e-cores.md) | Nome, ícone Aurora, cores de personalização do Windows |
| [08-bandeja.md](08-bandeja.md) | Ícone, painel, menu, atalho e início com o Windows |
| [09-instalacao-e-remocao.md](09-instalacao-e-remocao.md) | Instalar, reparar, atualizar e desinstalar sem deixar restos |
| [10-dados-e-formatos.md](10-dados-e-formatos.md) | Preset em JSON, preferências, importação de texto, memória dividida |
| [11-testes-e-resultados.md](11-testes-e-resultados.md) | O que passou, onde, com números, e o que falta testar |
| [12-continuacao.md](12-continuacao.md) | Estado de cada parte, como compilar, problemas conhecidos, próximos passos |
| [13-a-modelar.md](13-a-modelar.md) | Perguntas em aberto, com opções, sem decidir por Vander |
| [14-riscos.md](14-riscos.md) | Riscos e como tratar |
| [anexo-modelagem-original.md](anexo-modelagem-original.md) | O documento de modelagem, com todas as fontes |

Pastas de apoio:

- `imagens/`: as telas em PNG, no claro e no escuro.
- `telas-fonte/`: o HTML de cada tela, com cores, medidas e textos exatos. Não abre pronto no navegador, porque depende de um script que não está aqui. Serve para consulta.
- `icone/`: o ícone Aurora em `.ico`, PNG e SVG, e o script que o desenha.

## Estado em uma tabela

| Etapa | Situação |
| --- | --- |
| 1. Protótipo do motor | Pronto. Ouvido no PC de Vander |
| 2. Motor completo | Pronto e na `main`. No Windows, tocou no preset Plano. Falta ouvir os outros presets com música |
| 3. Bandeja e instalador | **Em andamento.** O código compila e abre no Wine, nunca rodou num Windows e tem problemas conhecidos |
| 4. Janela, modo simples e presets | Só modelada |
| 5. Modo avançado | Só modelada |
| 6. Versão de teste em outros computadores | Não começou |
