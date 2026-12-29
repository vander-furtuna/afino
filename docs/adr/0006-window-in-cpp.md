# 0006: Janela em C++, sem o projeto do Visual Studio

**Situação:** aceita em 28/12/2026, por escolha de Vander.

## Contexto

A janela usa WinUI 3, e faltava escolher entre C# e C++. A mesma janela, com os controles do modo simples, foi medida três vezes em cada linguagem no PC de Vander. O valor é o do meio.

| Medida | C# | C++ |
| --- | --- | --- |
| Memória só dela | 34,2 MB | 28,8 MB |
| Total, com as partes divididas com o Windows | 126,0 MB | 92,6 MB |
| Tempo até a janela existir | 395 ms | 140 ms |
| Tamanho em disco | 37,3 MB | 0,6 MB |

O C# compilado para código nativo não foi medido.

## Decisão

- C++ com C++/WinRT, em `src/window`. A memória pesou pouco: o motivo principal é usar direto o código de `core` e `application`, sem ponte nem cópia.
- O CMake continua sendo a única forma de compilar. `cmake/WindowsAppSdk.cmake` baixa só as partes necessárias do Windows App SDK, com versão e SHA-256 fixos, e gera os cabeçalhos com o `cppwinrt` do Windows SDK.
- As telas são arquivos XAML dentro do executável, lidos quando a janela abre.

## Consequências

- O compilador de XAML da Microsoft depende do MSBuild e não é usado. Por isso não há `x:Bind`, e um erro no XAML só aparece ao abrir a tela. Um teste monta a tela de verdade, sem mostrá-la.
- Esse teste é pulado onde não há o Windows App Runtime 2.5 ou mais novo.
- A janela precisa desse componente no computador. Levá-lo junto ou instalá-lo à parte continua em aberto.
- Fazer telas em C++ dá mais trabalho, e menos gente sabe WinUI em C++.
- A variante `asan` não compila a janela. O que dá para testar fora da tela fica em `application`.
