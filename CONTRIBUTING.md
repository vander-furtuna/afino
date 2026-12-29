# Como contribuir

Obrigado pelo interesse. Este guia tem o que você precisa para compilar, testar e enviar uma mudança.

## Idioma

| Em inglês | Em português |
| --- | --- |
| Pastas, arquivos, código, comentários e testes | Textos que a pessoa vê no app |
| Branches, commits, tags e títulos de pull request | Guias, documentos e descrições |

Issues e discussões podem ser em português ou inglês.

## Preparar o computador

Você precisa do Windows 11 de 64 bits, do Visual Studio 2022 ou mais novo com a carga **Desenvolvimento para desktop com C++** e do PowerShell 7. O CMake, o Ninja e o AddressSanitizer vêm nela.

Para o teste de conformidade do som, instale também o Python:

```powershell
python -m pip install -r tests/conformance/requirements.txt
```

A primeira compilação baixa cerca de 105 MB do NuGet, com as partes do Windows App SDK que a janela usa. Para abrir a janela, o computador precisa do Windows App Runtime 2.5 ou mais novo.

## Compilar e testar

```powershell
./scripts/build.ps1
```

| Preset | Para que serve |
| --- | --- |
| `dev` | O dia a dia |
| `asan` | Encontra erros de memória |
| `release` | A entrega. Um aviso do compilador para a compilação |

Escolha com `-Preset asan`. Os programas ficam em `build/<preset>/bin`. O Visual Studio e o VS Code também abrem a pasta e reconhecem os presets.

**Nenhum teste automático instala nada, para o som ou pede administrador.** Os de integração usam só uma chave própria em `HKEY_CURRENT_USER` e a apagam no fim.

> [!WARNING]
> O alvo `installer_simulated` só finge o serviço de som: ele mexe no registro e nos arquivos de verdade. Use apenas numa máquina virtual.

## Arquitetura

As dependências apontam sempre para dentro:

```text
engine, tray, window, installer, cli ──► windows ──► application ──► core
            programas                   adaptadores   casos de uso    regras
```

| Pasta | O que entra | O que não entra |
| --- | --- | --- |
| `src/core` | Filtros, presets, ajuste e preferências, em C++ puro | Windows, arquivos, registro |
| `src/application` | Casos de uso e as portas, que são as interfaces de que eles precisam | Windows |
| `src/windows` | Adaptadores: registro, serviço de som, memória dividida | Regras de negócio |
| `src/engine`, `tray`, `window`, `installer`, `cli` | Os programas, que ligam as peças | Regras que dariam para testar em `core` ou `application` |

Um teste para a compilação se `core` ou `application` incluírem `windows.h`. Os motivos estão em [docs/adr](docs/adr/).

### Regras do caminho do som

Em `Engine::process` e `APOProcess`: sem alocar memória, sem trava, sem arquivo, sem registro e sem exceção. Uma falha ali tira o som do computador inteiro.

## Testes

Escreva o teste antes ou junto da mudança. Defeito corrigido ganha um teste que falha sem a correção.

| Tipo | Onde | Confere |
| --- | --- | --- |
| Unidade | `tests/unit` | `core` e `application`, com um registro em memória |
| Integração | `tests/integration` | Adaptadores contra o Windows, e a DLL de verdade |
| Conformidade | `tests/conformance` | O som, contra um cálculo independente no SciPy |

Som, instalação e bandeja também precisam de teste manual. O roteiro está em [docs/11-tests-and-results.md](docs/11-tests-and-results.md).

## Git Flow

| Branch | Sai de | Volta para | Uso |
| --- | --- | --- | --- |
| `main` | | | Só versões publicadas, cada uma com uma tag `vX.Y.Z` |
| `develop` | `main` | | Integração do que vai na próxima versão |
| `feature/<name>` | `develop` | `develop` | Função, melhoria, documentação ou correção comum |
| `release/<x.y.z>` | `develop` | `main` e `develop` | Preparo de uma versão: só ajustes finais |
| `hotfix/<x.y.z>` | `main` | `main` e `develop` | Correção urgente de uma versão publicada |

Quem não tem acesso de escrita faz um fork e abre o pull request para `develop`.

### Commits

Em inglês, no formato [Conventional Commits](https://www.conventionalcommits.org/), no imperativo:

```text
fix(installer): return an error when an output is refused
```

- **Tipos:** `feat`, `fix`, `docs`, `test`, `refactor`, `perf`, `build`, `ci` e `chore`.
- **Escopos:** `core`, `application`, `windows`, `engine`, `tray`, `installer` e `cli`.
- **Mudança incompatível:** `!` depois do tipo e uma linha `BREAKING CHANGE:` no fim.

### Pull requests

1. Um assunto por pull request, o menor possível.
2. As verificações automáticas precisam passar.
3. O merge é feito por quem mantém o projeto. Em `develop`, com squash. Em `main`, com merge commit, para o histórico das versões continuar ligado.

### Publicar uma versão

1. Abra `release/x.y.z` a partir de `develop`.
2. Mude a versão em `CMakeLists.txt`, o único lugar em que ela é escrita, e feche a seção do `CHANGELOG.md`.
3. Faça o merge em `main`, crie a tag `vX.Y.Z` e leve o mesmo conteúdo de volta para `develop`.

## Licença

O Afino usa a [Apache 2.0](LICENSE). Ao enviar uma contribuição, você concorda em distribuí-la sob a mesma licença. Não copie código de projetos com licença incompatível, como o Equalizer APO, que é GPL.
