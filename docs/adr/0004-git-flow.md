# 0004: Git Flow, com Conventional Commits

**Situação:** aceita em 28/12/2026, por escolha de Vander.

## Contexto

O Afino é instalado no computador das pessoas, com versões numeradas, e uma versão publicada pode precisar de correção enquanto a próxima está em andamento.

## Decisão

- Git Flow: `main`, `develop`, `feature/*`, `release/*` e `hotfix/*`.
- Nomes, commits, tags e títulos em inglês. Commits no formato Conventional Commits, e versões em SemVer.
- O merge é sempre de quem mantém o projeto.

## Consequências

- `release` e `hotfix` precisam voltar também para `develop`. Esquecer isso faz uma correção sumir na versão seguinte.
- Commits anteriores a esta decisão continuam em português.
