# Abrir o projeto e publicar a beta

Preparo da primeira versão pública, a `v0.5.0-beta.1`. Decisão de Vander em 30/12/2026: abrir o código e publicar pelo GitHub, deixando claro que é beta. A assinatura digital ficou para depois.

## O que já foi conferido

| Item | Resultado em 30/12/2026 |
| --- | --- |
| Senhas, chaves, documentos, telefones e pastas pessoais em todo o histórico | Nada encontrado |
| E-mail de quem fez os commits | Fica visível para todos |
| Licença, créditos, guia de contribuição, conduta e segurança | Prontos |
| Licença das partes da Microsoft | Vai no instalador, que avisa antes de instalar |

## Ordem

1. **Feito:** juntar este preparo à `develop`.
2. **Feito:** criar a branch `release/0.5.0`, fechar o [CHANGELOG.md](../CHANGELOG.md) com a data e abrir o PR para a `main`.
3. **Feito em 31/12/2026:** instalar por cima no PC de Vander e conferir som, versão e desinstalação. A branch não mudou o código depois desse teste.
4. **Feito:** Vander confirma e torna o repositório público. Depois disso, cópias podem ficar com outras pessoas, mesmo que ele volte a ser privado.
5. **Feito:** no GitHub, ligar o relato privado de falhas de segurança e proteger a `main` e a `develop`.
6. **Feito em 31/12/2026:** fazer o merge na `main`, criar a tag `v0.5.0-beta.1` e esperar o GitHub gerar o instalador.
7. **Feito em 31/12/2026:** instalar por cima o arquivo gerado pelo GitHub, que é o que as pessoas vão baixar, e conferir o som.
8. **Feito em 31/12/2026:** publicar em Releases, marcada como **pre-release**, com o instalador e o SHA-256. O GitHub troca o espaço do nome por ponto: `Instalar.Afino.exe`.
9. **Feito em 31/12/2026:** levar a `main` de volta para a `develop`.

A tag precisa ser igual à versão do `CMakeLists.txt`: `scripts/check-release-files.ps1` recusa uma diferente. Na próxima beta, mude `AFINO_PRERELEASE` para `beta.2`. Na versão final, deixe vazio.

Depois de publicar, atualize o site: no repositório `afino-site`, troque `VERSION` e os tamanhos em `src/features/download/constants/release.constant.ts`. Sem isso, o botão continua baixando a versão anterior.

## Se o antivírus acusar o instalador

O Microsoft Defender acusou o instalador gerado pelo GitHub de `Trojan:Win32/Sabsik.FL.A!ml`. Era alarme falso: o arquivo foi enviado à Microsoft, que respondeu que ele não é malware e retirou a detecção em 31/12/2026.

A próxima versão é outro arquivo e pode ser acusada de novo. Antes de publicar, abra o instalador do GitHub com o antivírus ligado. Se ele acusar, envie o arquivo em <https://www.microsoft.com/wdsi/filesubmission> e espere a resposta. Não desligue o antivírus nem crie exceção.

## Notas da versão

```markdown
**Primeira versão pública do Afino, ainda em beta.** Ela funciona, mas foi testada em poucos computadores e pode ter falhas.

## O que tem

- Equalizador para o som inteiro do Windows, com um ajuste para cada saída
- 26 presets, modos Simples, Faixas e Avançado, com medidores e até 20 filtros
- Presets seus, com importação e exportação no formato do Equalizer APO e do AutoEq
- Ícone na bandeja, atalho Ctrl + Alt + F9 e início opcional com o Windows

## Antes de instalar

- Crie um ponto de restauração e comece com o volume baixo. O som para por alguns segundos.
- O Windows mostra um aviso, porque o instalador não tem assinatura digital. Use "Mais informações" e "Executar assim mesmo".
- O instalador pode ligar a chave `DisableProtectedAudioDG`, que vale para o computador inteiro e pode deixar sem som programas com áudio protegido. A desinstalação desfaz.
- Jogos com anti-cheat podem recusar o Afino.
- Precisa do Windows 11, com processador Intel ou AMD de 64 bits.

Encontrou uma falha? Abra uma issue e diga a versão do Windows e a saída de som. Contar que funcionou também ajuda.
```
