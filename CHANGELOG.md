# Changelog

O formato segue o [Keep a Changelog](https://keepachangelog.com/) e as versões seguem o [SemVer](https://semver.org/).

## [Unreleased]

## [0.5.0-beta.1] - 2026-12-31

Primeira versão pública, em beta.

### Added

- Motor de áudio com 26 presets, limitador e troca sem estalo.
- Bandeja e instalador.
- A janela, o instalador e a lista de aplicativos do Windows mostram que esta é uma versão beta.
- O instalador avisa quando o Equalizer APO está no computador, porque os dois ajustes se somam.
- Janela em WinUI 3, com o modo simples: curva, graves, médios, agudos, força do preset e comparação.
- Presets da pessoa: salvar o ajuste atual, renomear e apagar pela janela. Eles aparecem também na bandeja.
- Prévia da curva no botão de cada preset, na janela e no painel da bandeja.
- A janela vai no instalador, com as partes do Windows App SDK que usa, e abre pelo ícone de abrir janela do painel ou pelo menu da bandeja.
- Barra de título com o ícone do Afino ao lado do nome.
- Menu lateral na janela, com a chave geral e a tela de configurações: início com o Windows, atalho, reparo, desinstalação e créditos.
- Ações que apagam ou descartam aparecem em vermelho, com lixeira ou X, na janela, na bandeja e no instalador.
- Modo Faixas: 10 controles verticais, de 31 Hz a 16 kHz, que partem do formato do preset em uso.
- Modo avançado: até 20 filtros por ajuste, com pontos na curva, valores digitados, desfazer e refazer.
- Pré-ganho manual no modo Avançado, com medidores do pico de cada lado e o aviso de quando o limitador agiu.
- Importar e exportar presets em texto, no formato do Equalizer APO e do AutoEq.
- "Novo preset", que começa do som original no modo Faixas, e "Duplicar", que copia qualquer preset para um da pessoa.
- Tela de presets: a lista com filtros, a origem, a explicação e a curva de cada um.
- Tela de dispositivos: um preset e uma chave para cada saída de som, inclusive as desconectadas.
- O aviso da janela resolve o problema com um botão: abrir o Afino, reparar ou adicionar a saída.
- Compilação com CMake, testes automáticos e guias de colaboração.

### Changed

- O ícone do Afino perdeu a borda branca translúcida, para seguir os ícones novos da Microsoft.
- O menu Iniciar e o fim da instalação abrem a janela, e não mais o painel da bandeja. O início com o Windows continua só com o ícone.
- "Segure para comparar" toca o som original no mesmo volume do preset.
- Escolher um preset ou mover um controle liga o equalizador.
- O atalho padrão é Ctrl + Alt + F9. O anterior, Ctrl + Alt + E, impedia de digitar ° com AltGr + E.

### Fixed

- No Windows 10, os ícones de abrir janela e da lixeira usam a fonte que ele tem.
- O instalador silencioso terminava com sucesso mesmo quando uma saída recusava o motor.
- Uma instalação interrompida entre duas gravações no registro deixava um valor na saída de som.
- A janela aberta por um Terminal de administrador não mostrava a saída de som.
- Com o computador muito ocupado, a janela podia ficar até um minuto mostrando um estado antigo.
- O motor parava de aceitar presets depois de fechar e abrir a bandeja com a música tocando.
- Espaço ou Enter logo depois de abrir o painel da bandeja desligava o equalizador, porque a chave já vinha selecionada.
- O motor não entrava em saídas cujo driver aponta para efeitos que o Windows não encontra, como um fone Bluetooth JBL. O instalador agora anota o motor fora da lista desses efeitos, sem mexer nela.
- O ícone da bandeja ficava fino demais, principalmente em 16 pixels.

[Unreleased]: https://github.com/vander-furtuna/afino/compare/v0.5.0-beta.1...develop
[0.5.0-beta.1]: https://github.com/vander-furtuna/afino/releases/tag/v0.5.0-beta.1
