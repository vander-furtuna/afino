# Arquitetura

São três programas separados, para que a parte pesada não fique aberta. [Proposta], com o motor próprio [Decidido].

```text
 programas ──► mistura do Windows ──► MOTOR (motor.dll) ──► fone ou caixa
 (música,                             dentro do audiodg.exe
  jogo, vídeo)                             ▲
                                           │ memória dividida, uma por saída:
                                           │ ajuste + sinal de vida
                                           │
                    BANDEJA (afino.exe) ───┘
                    fica aberta, sem administrador
                       ▲            │
        abre só quando │            │ abre com permissão de administrador
        você precisa   │            ▼
                    JANELA        MANUTENÇÃO (manutencao.exe)
                    WinUI 3       instala, repara, muda saídas, desinstala
                    [em andamento]
```

| Peça | Linguagem | Onde roda | Situação |
| --- | --- | --- | --- |
| Motor | C++, DLL | Serviço de áudio do Windows (`audiodg.exe`) | [Implementado], na `main` |
| Bandeja | C++, Win32 e GDI+ | Sessão de quem usa, sem administrador | Em andamento |
| Instalador e manutenção | C++, Win32 | Administrador, só quando chamado | Em andamento |
| Janela | C++, WinUI 3 | Sessão de quem usa, processo à parte que encerra ao fechar | Em andamento. Modo simples pronto, pedindo à bandeja. Vai no instalador, com as partes do Windows App SDK que usa |

O motor não pode ser em C#, porque roda em tempo real dentro do serviço de som.

## Regras de comportamento

- **O equalizador funciona enquanto o ícone está na bandeja.** Sair pelo ícone devolve o som original. [Proposta]
- **Se a bandeja cair ou for encerrada,** o motor percebe em até 6 segundos e volta ao som original, sem estalo. [Implementado], testado com a DLL no Wine.
- **Se o motor receber um valor inválido,** ele corrige o que saiu do limite ou recusa o ajuste inteiro e mantém o último bom. [Implementado]
- **O motor nunca lê arquivos nem JSON.** Ele só recebe números, em tamanho fixo. [Implementado]
- **Nada aloca memória, trava ou chama o sistema enquanto toca,** fora a leitura do relógio. [Implementado]

## Como a bandeja fala com o motor

Uma memória dividida por saída, com o nome `Global\AfinoMotor-{GUID DA SAÍDA EM MAIÚSCULAS}`. Existe também `Global\AfinoMotor-GERAL`, para quando o Windows não diz ao motor em que saída ele está. O código está em `src/windows/shared_memory.h` e `src/core/settings.h`.

| Campo | Quem escreve | Para que serve |
| --- | --- | --- |
| `settings` | Bandeja | O ajuste: ligado, limitador, pré-ganho e até 23 bandas |
| `heartbeat` | Bandeja, a cada 2 s | "Ainda estou aberta", em milissegundos sem contar o tempo suspenso |
| `version`, `created`, `prepared`, `refused`, `rate`, `channels`... | Motor | Prova de uso e diagnóstico |
| `frames`, `busyTicks`, `slowestMicros` | Motor | Quanto som passou e quanto custou |
| `inputEnergy`, `outputEnergy`, `lowestGainMilli` | Motor | Volume antes e depois, e quanto o limitador segurou |
| `peakLeft`, `peakRight`, `held` | Motor. A bandeja zera ao ler | O pico de cada lado e quanto o limitador segurou desde a última leitura, para os medidores. Com mais de dois canais, eles se alternam entre os dois lados |

Detalhes que importam:

- **Quem cria a memória é o motor ou o instalador.** Usuário comum não pode criar objetos `Global\`, então a bandeja só abre e tenta de novo a cada 2 s. Com nada tocando, a memória pode não existir, e isso é normal.
- **Permissões:** sistema, serviço local e administradores têm tudo; quem está usando o computador (`IU`) pode ler e escrever. Por isso o motor confere cada valor que recebe.
- **Escrita sem trava:** `Mailbox` usa um contador ímpar e par. Quem lê no meio de uma escrita desiste e tenta no bloco seguinte. Só um escreve por vez.
- **`owned = 1`** marca o ajuste do app, que só vale com o sinal de vida em dia. O comando de teste usa `owned = 0`, sem prazo.
- **Mudou a estrutura `Settings`? Troque `kMagic`,** para que um motor antigo recuse o ajuste novo em vez de ler errado. `Shared` não tem versão própria no nome: ao mudar o tamanho dela, atualize motor e bandeja juntos, com o serviço de som parado.

## Duas pessoas no mesmo computador

Cada sessão tem a própria bandeja. Só a de quem está usando o computador escreve no motor: ao trocar de usuário, a outra se despede e fica quieta. O código existe na bandeja e não foi testado.
