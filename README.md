# Afino

Equalizador de som nativo para Windows 11, leve e de código aberto. [Read in English](README.en.md).

> [!WARNING]
> O Afino está em desenvolvimento e ainda não tem uma versão para uso no dia a dia.

- **Som do sistema inteiro:** o motor roda dentro do serviço de áudio do Windows, sem driver e sem placa de som virtual.
- **Do iniciante ao avançado:** 26 presets, 10 faixas com controles deslizantes e até 20 filtros ajustáveis.
- **Sem restos:** a desinstalação devolve o registro ao que era.

## Situação

| Parte | Situação |
| --- | --- |
| Motor de áudio | Pronto, e ouvido num Windows |
| Bandeja e instalador | Em andamento |
| Janela em WinUI 3 | Em andamento, com os modos Simples, Faixas e Avançado |

## Compilar

Com o Visual Studio 2022 ou mais novo, carga **Desenvolvimento para desktop com C++**, e o PowerShell 7:

```powershell
./scripts/build.ps1
```

## Onde está cada coisa

| Pasta | O que tem |
| --- | --- |
| [src/core](src/core) | Filtros, presets e preferências, sem Windows |
| [src/application](src/application) | Casos de uso e as portas |
| [src/windows](src/windows) | Adaptadores para o Windows |
| [src/engine](src/engine/README.md) | A DLL que o serviço de áudio carrega |
| [src/tray](src/tray/README.md) e [src/installer](src/installer) | Bandeja e instalador |
| [src/cli](src/cli) | Ferramenta de teste por linha de comando |
| [tests](tests) | Testes de unidade, integração e conformidade |
| [docs](docs/README.md) | Modelagem, decisões e próximos passos |

## Participar

Leia o [guia de contribuição](CONTRIBUTING.md) e o [código de conduta](CODE_OF_CONDUCT.md). Falhas de segurança seguem o [SECURITY.md](SECURITY.md). A assinatura dos programas segue a [Code signing policy](CODE_SIGNING_POLICY.md).

## Licença

[Apache 2.0](LICENSE). Os créditos estão em [NOTICE](NOTICE). O instalador também leva partes do Windows App SDK, da Microsoft, com licença própria.
