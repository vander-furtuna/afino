# Instalação e remoção

O pedido de Vander é desinstalar "sem dor de cabeça". Código em `src/installer/installer.cpp`, que usa `src/windows/system.h`. **Em andamento:** instalou e desinstalou nos fones de Vander sem deixar restos. No Wine, a desinstalação falhou num caso que ainda falta confirmar. Veja [12-continuation.md](12-continuation.md).

## Regras [Proposta]

- **Administrador só** ao instalar, reparar, atualizar, mudar as saídas e desinstalar. No dia a dia, nunca.
- **Sem reiniciar o computador.** O serviço de som reinicia, com alguns segundos de silêncio.
- **O que não é do Afino fica como está,** o Equalizer APO incluído.
- **Aceite:** comparar registro e pastas antes e depois, com diferença zero.

## O que entra e como sai

| O que | Onde | Como sai |
| --- | --- | --- |
| `motor.dll`, `afino.exe`, `manutencao.exe` | `C:\Program Files\Afino` | Arquivos e pasta apagados |
| Janela e as partes do Windows App SDK | `C:\Program Files\Afino\janela` | Pasta apagada inteira |
| Registro do efeito | `HKLM\SOFTWARE\Classes` | Chaves removidas |
| Ligação a cada saída | `FxProperties` da saída | Volta ao valor guardado antes |
| `DisableProtectedAudioDG` | `HKLM\…\CurrentVersion\Audio` | Volta ao valor anterior, se nenhum outro efeito depender dela |
| Estado para desfazer | `HKLM\SOFTWARE\Afino` | Removido por último, só se o resto deu certo |
| Entrada em Aplicativos | `HKLM\…\Uninstall\Afino` | Removida |
| Atalho no menu Iniciar | Pasta comum de programas | Removido |
| Início com o Windows | `HKCU\…\Run`, valor `Afino` | Removido de quem está com sessão aberta |
| Preferências e presets da pessoa | `%APPDATA%\Afino` | A pessoa escolhe: guardar ou apagar |

## O registro do estado anterior

Em `HKLM\SOFTWARE\Afino`:

| Valor | Conteúdo |
| --- | --- |
| `ProtecaoAntes` | Como `DisableProtectedAudioDG` estava: 0, 1 ou 2 (não existia) |
| `{GUID}` | O que foi feito na saída. Bit 1: modos criados. Bit 2: chave criada. Bit 4: já havia lista. Bit 8: entrou na lista. Do bit 256 em diante: a etapa |
| `Lista {GUID}` e `Original {GUID}` | A lista de efeitos de antes, para voltar idêntica |

**`DisableProtectedAudioDG`:** se já estava em 1, o Afino não a altera, nem ao sair. Se estava desligada e o Equalizer APO foi instalado depois, ela fica ligada, porque ele depende dela.

**Efeitos do fabricante sem registro:** alguns drivers apontam para efeitos que o Windows não encontra. O Windows então ignora a lista inteira, com o motor junto se ele estiver nela. Quando nenhum efeito das listas da saída tem registro, o motor vai para o campo de efeito único da etapa, e as listas ficam como estão. Um efeito conta como registrado se está em `HKLM\SOFTWARE\Classes\AudioEngine\AudioProcessingObjects` ou se a saída tem o valor `{efeito},100`, que aponta para o dispositivo dele.

**Driver que reescreveu a saída:** se o motor já não está lá, a remoção não mexe nos valores novos.

## O programa de instalação

Um executável só, feito com caixas de diálogo do Windows. Ele carrega a DLL, a bandeja e a janela dentro e fica na pasta como `manutencao.exe`.

| Chamada | O que faz |
| --- | --- |
| Sem nada, primeira vez | Pergunta a saída, ou todas, e instala |
| Sem nada, já instalado | Oferece saídas, atualizar ou reparar, e desinstalar |
| `/saidas` | Coloca ou tira o Afino de uma saída |
| `/reparar` | Regrava os arquivos e recoloca o motor onde ele falta |
| `/desinstalar` | Pergunta sobre as preferências e remove |
| `/silencioso`, com `/saida {GUID}` | Faz sem perguntar |

**Ao terminar:** a primeira instalação abre a janela, como Vander pediu. Depois de atualizar, reparar ou mudar as saídas, a janela também abre se o instalador precisou fechar o Afino. O som volta antes, porque o ícone é o primeiro a abrir. No modo silencioso, nada abre.

**Resposta para quem chamou:** 0 quando tudo deu certo e 1 quando algo falhou, inclusive se só uma das saídas recusou o motor. Nesse caso, o app continua instalado nas outras. No modo silencioso, os detalhes saem como texto. Se a pessoa cancelar, a resposta é 2.

**Equalizer APO:** se ele está no computador, o instalador avisa antes de instalar e na escolha de saídas. O aviso não impede nada, e vale para o computador, sem conferir em quais saídas ele está ativo.

**Partes da Microsoft:** a janela usa arquivos do Windows App SDK, que têm licença própria. O instalador avisa na primeira instalação, e a licença fica em `janela\licenca-microsoft.txt`. O motivo de levá-los junto está em [adr/0008](adr/0008-window-carries-its-runtime.md).

A ordem da instalação: fecha a janela e a bandeja, grava a janela, para o som, guarda o estado, grava os arquivos, registra o efeito, tenta as etapas em cada saída conferindo o uso, cria a entrada em Aplicativos e abre a bandeja sem administrador. Se nenhuma saída aceitar na primeira instalação, desfaz tudo.

**Desvio da modelagem** [Decidido]: o documento previa o Inno Setup. O instalador próprio fica, pelos motivos em [adr/0005](adr/0005-own-installer.md).

O instalador não tem assinatura, então o SmartScreen pode mostrar um aviso.
