# Segurança

O motor do Afino roda dentro do serviço de áudio do Windows, e o instalador roda como administrador. Por isso, falhas nesses pontos são tratadas com prioridade.

## Como relatar

**Não abra uma issue pública.** No GitHub, use a aba **Security** e o botão **Report a vulnerability**. Só quem mantém o projeto vê o relato.

Inclua a versão do Afino e do Windows, os passos para repetir e o que alguém conseguiria fazer com a falha.

## Versões com suporte

Enquanto o projeto estiver antes da 1.0, só a versão mais recente recebe correções.

## O que já se sabe

- A DLL do motor ainda não é assinada. Para carregá-la, o instalador liga a chave `DisableProtectedAudioDG`, que vale para o computador inteiro.
- Quem está usando o computador pode escrever na memória dividida com o motor. O motor trata todo valor recebido como não confiável e confere os limites.
