# Afino

Equalizador de som nativo para Windows 11, leve e de código aberto. [Read in English](README.en.md).

**[afino.vander.tec.br](https://afino.vander.tec.br)**: conheça, teste com música no navegador e baixe.

> [!WARNING]
> **Versão beta.** O Afino já funciona, mas foi testado em poucos computadores e pode ter falhas. Crie um ponto de restauração antes de instalar e comece com o volume baixo.

<img alt="Janela do Afino no modo Avançado, com a curva, os medidores e a lista de filtros" src="docs/images/window-dark.png">

- **Som do sistema inteiro:** o motor roda dentro do serviço de áudio do Windows, sem driver e sem placa de som virtual.
- **Do iniciante ao avançado:** 26 presets, graves e agudos simples, 10 faixas com controles deslizantes e até 20 filtros ajustáveis.
- **Um ajuste para cada saída:** o fone e a caixa de som guardam presets diferentes.
- **Troca com outros programas:** importa e exporta filtros no formato do Equalizer APO e do AutoEq.
- **Sem restos:** a desinstalação devolve ao Windows as configurações de som de antes.

## Baixar

Baixe pelo [site](https://afino.vander.tec.br) ou em [Releases](https://github.com/vander-furtuna/afino/releases), no arquivo `Instalar.Afino.exe`. Precisa do Windows 11, com processador Intel ou AMD de 64 bits, e de permissão de administrador para instalar.

**O Windows mostra um aviso ao abrir o instalador,** porque ele ainda não tem assinatura digital. Confira se baixou do site ou desta página e escolha "Mais informações" e "Executar assim mesmo". Cada versão traz o SHA-256 do arquivo, para você comparar:

```powershell
Get-FileHash '.\Instalar.Afino.exe'
```

## Antes de instalar

- **O som para por alguns segundos** ao instalar, atualizar e remover.
- **O instalador pode ligar a chave `DisableProtectedAudioDG`,** que vale para o computador inteiro. Com ela, programas com som protegido podem ficar sem som. A desinstalação devolve a chave ao que era, a não ser que outro efeito de som dependa dela.
- **Jogos com anti-cheat podem recusar o Afino.** Não há garantia de compatibilidade.
- **Use só um equalizador por saída.** Com o Equalizer APO na mesma saída, os dois ajustes se somam.

**Para remover:** Configurações do Windows, Aplicativos, Afino. Se o som não voltar, reinicie o computador.

## Privacidade

O código do Afino não acessa a internet e não tem conta nem telemetria. Seus ajustes ficam no computador, em `%APPDATA%\Afino`. A janela usa partes do Windows App SDK, da Microsoft, que [diz coletar dados de uso](https://github.com/microsoft/WindowsAppSDK#data-collection). O Afino não controla nem recebe esses dados.

## Ajudar a testar

Relatos de computadores, fones e placas de som diferentes ajudam muito, inclusive quando tudo funciona. Siga o [roteiro de teste](docs/15-compatibility-tests.md) ou [conte o que aconteceu](https://github.com/vander-furtuna/afino/issues/new/choose).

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
| [src/window](src/window), [src/tray](src/tray/README.md) e [src/installer](src/installer) | Janela, bandeja e instalador |
| [src/cli](src/cli) | Ferramenta de teste por linha de comando |
| [tests](tests) | Testes de unidade, integração e conformidade |
| [docs](docs/README.md) | Modelagem, decisões e próximos passos |

## Participar

Leia o [guia de contribuição](CONTRIBUTING.md) e o [código de conduta](CODE_OF_CONDUCT.md). Falhas de segurança seguem o [SECURITY.md](SECURITY.md).

## Licença

[Apache 2.0](LICENSE). Os créditos estão em [NOTICE](NOTICE). O instalador também leva partes do Windows App SDK, da Microsoft, com licença própria.
