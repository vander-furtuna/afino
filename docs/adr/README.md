# Decisões de arquitetura

Cada arquivo registra uma decisão, o motivo e o que ela custa. Uma decisão aceita não é reescrita: a nova aponta para a antiga.

| Nº | Decisão |
| --- | --- |
| [0001](0001-ports-and-adapters.md) | Portas e adaptadores, com o núcleo sem Windows |
| [0002](0002-cmake-and-msvc.md) | CMake com presets e MSVC |
| [0003](0003-testing-strategy.md) | Catch2 e três níveis de teste |
| [0004](0004-git-flow.md) | Git Flow, com Conventional Commits |
| [0005](0005-own-installer.md) | Instalador próprio, em vez do Inno Setup |
| [0006](0006-window-in-cpp.md) | Janela em C++, compilada pelo CMake |
| [0007](0007-tray-owns-the-settings.md) | A bandeja é a dona do ajuste, e a janela pede |
| [0008](0008-window-carries-its-runtime.md) | A janela leva as partes do Windows App SDK que usa |
