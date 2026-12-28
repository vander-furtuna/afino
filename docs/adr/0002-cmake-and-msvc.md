# 0002: CMake com presets e MSVC

**Situação:** aceita em 28/12/2026. Substitui os scripts `compilar.sh`, com Zig.

## Contexto

Os scripts só rodavam bem no Linux e não tinham testes, análise de memória nem integração com editores. A janela em WinUI 3 vai pedir as ferramentas da Microsoft.

## Decisão

- CMake com `CMakePresets.json`, que o Visual Studio, o VS Code e o terminal entendem.
- MSVC de 64 bits, C++20, `/W4`, e avisos como erros em `release`.
- Biblioteca do C++ embutida nos programas (`/MT`), porque a DLL roda dentro do serviço de som e não pode depender de uma instalação à parte.
- `scripts/build.ps1` é o mesmo comando no computador e no GitHub.
- A única dependência é o Catch2, só nos testes, com versão e SHA-256 fixos. Um gerenciador de pacotes, como o vcpkg, entra quando houver mais.

## Consequências

- Não se compila mais no Linux.
- A DLL que rodou no PC de Vander foi feita com o Zig. A do MSVC passou nos testes automáticos, mas **precisa ser ouvida num Windows** antes de uma versão.
