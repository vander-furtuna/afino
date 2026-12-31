# 0003: Catch2 e três níveis de teste

**Situação:** aceita em 28/12/2026.

## Decisão

- **Unidade,** em Catch2, para `core` e `application`. Inclui um teste que conta alocações e prova que tocar e trocar de ajuste não aloca memória.
- **Integração,** para os adaptadores contra o registro de verdade, numa chave própria do usuário, e para a DLL carregada fora do serviço de som.
- **Conformidade,** em Python, porque o SciPy é um cálculo independente. Reescrever em C++ faria o teste repetir os nossos próprios erros.
- AddressSanitizer em toda verificação automática.

## Consequências

- O que depende do serviço de som, da tela e do ouvido continua manual.
- O RealtimeSanitizer, do Clang, faria a verificação de tempo real de forma mais completa. Fica para quando `core` também compilar com Clang.
