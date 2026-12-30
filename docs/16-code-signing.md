# Assinatura gratuita

Preparo do pedido à SignPath Foundation. **Nada foi enviado,** e a aprovação não é garantida. As regras foram lidas em 30/12/2026, em [signpath.org/terms](https://signpath.org/terms.html).

## O que muda se der certo

- O instalador deixa de aparecer como de autor desconhecido. Quem aparece é a "SignPath Foundation".
- **O aviso do SmartScreen não some na hora.** Um programa assinado também [precisa ganhar reputação](https://learn.microsoft.com/windows/apps/package-and-deploy/smartscreen-reputation).
- A chave `DisableProtectedAudioDG` continua necessária, porque o motor precisaria de uma assinatura da própria Microsoft.

## Dúvidas que decidem o pedido

| Regra | No Afino |
| --- | --- |
| Nenhuma parte que não seja de código aberto, salvo bibliotecas do sistema | A janela leva arquivos do Windows App SDK, já assinados pela Microsoft |
| Não contornar proteções do ambiente | O instalador liga `DisableProtectedAudioDG`, com aviso, e a desinstalação desfaz |
| Não enviar dados sem a pessoa pedir | O código do Afino não acessa a internet. A Microsoft diz que o Windows App SDK coleta dados de uso, e falta saber quais neste caso |

## Situação

| Exigência | Situação |
| --- | --- |
| Licença aberta, desinstalador e aviso do que muda | Pronto |
| Nome e versão iguais em todos os programas | Pronto. `scripts/check-release-files.ps1` confere |
| Política de assinatura | Rascunho em [CODE_SIGNING_POLICY.md](../CODE_SIGNING_POLICY.md) |
| Instalador gerado a partir do código | `.github/workflows/installer.yml` |
| Verificação em duas etapas no GitHub e na SignPath | Vander confere |
| Repositório público | Falta. O histórico fica visível, com os e-mails dos commits |
| Versão publicada, no formato que será assinado | Falta |

## Ordem sugerida

1. Enviar a mensagem abaixo. Se a resposta for não, os outros passos deixam de ser urgentes.
2. Terminar os testes da [etapa 6](15-compatibility-tests.md).
3. Abrir o repositório e publicar a primeira versão, ainda sem assinatura.
4. Fazer o pedido em [signpath.org/apply](https://signpath.org/apply.html).
5. **Só depois do sim,** ligar a assinatura à geração do instalador. Ela tem duas fases: assinar o motor, a bandeja e a janela, montar o instalador com eles e assinar o instalador.

O instalador é gerado quando uma tag `v*` é enviada. O botão para gerar à mão só aparece no GitHub quando o arquivo chegar à `main`. Ele fica guardado por 14 dias, sem assinatura, e nada é publicado.

## Mensagem

Para enviar pelo contato do site da SignPath. Enquanto o repositório for privado, ela não traz o link.

```text
Subject: Is my open source project eligible? Three questions before I apply

Hello,

I maintain Afino, a free sound equalizer for Windows, written in C++ under the
Apache License 2.0. The repository is still private. Before I open it and apply
for a free certificate, I would like to check three points of your terms.

1. Windows App SDK files
The app window uses WinUI 3. The installer carries unmodified Windows App SDK
files, already signed by Microsoft, so that people do not have to install the
runtime apart. They are under a Microsoft license, not an open source one.
Do they count as System Libraries, or would they make the project ineligible?
We would sign only our own files.

2. A Windows audio setting
Afino runs as an audio processing object (APO) inside the Windows audio
service. Windows only loads an APO without a Microsoft signature when the
registry value DisableProtectedAudioDG is 1. This applies to the whole computer
and turns off a protection for audio effects, so apps with protected audio may
lose sound. Our installer explains this before it starts, and uninstalling puts
the previous value back, unless another audio effect needs it. Would this break
your rule about circumventing security measures?

3. Usage data
Our own code does not access the internet. However, Microsoft says that the
Windows App SDK project collects usage data. We say so in our draft code signing
policy. Is that enough for your privacy requirement?

Releases will be built from source by GitHub Actions, and I will approve each
signing request by hand. I can send the draft policy or give you access to the
repository if that helps.

Thank you,
[name]
```
