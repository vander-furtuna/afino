# Dados e formatos

## Preset em JSON [Proposta, para exportar]

Um arquivo legível por preset, fácil de copiar e compartilhar:

```json
{
  "versao": 1,
  "id": "b7c1",
  "nome": "Meu fone Bluetooth",
  "origem": "usuario",
  "baseadoEm": "grave-de-referencia",
  "preGanho": { "modo": "auto", "valorDb": 0 },
  "bandas": [
    { "ativa": true, "tipo": "prateleiraGrave", "hz": 105, "ganhoDb": 6, "q": 0.71 },
    { "ativa": true, "tipo": "sino", "hz": 3200, "ganhoDb": -2.5, "q": 2 }
  ]
}
```

Os outros nomes de tipo ainda não foram escolhidos. [Em aberto]

- **Saída guarda:** identificador do Windows, nome, preset, tom (graves, médios e agudos), força e ligada ou não.
- **Ajustes guardam:** início com o Windows, atalho, comportamento ao fechar e limitador. O tema saiu da lista, porque o app segue o do Windows.

## Preferências da bandeja [em andamento]

`%APPDATA%\Afino\preferencias.txt`, em UTF-8. A gravação vai para um arquivo ao lado, que depois troca de lugar com o antigo.

```text
ligado=1
atalho=0
{GUID DA SAÍDA}=Rock
{GUID DA SAÍDA}.AJUSTE=35;0;-20;100
{GUID DA SAÍDA}.DESLIGADA=1
```

`atalho`: 0 é Ctrl + Alt + E, 1 é Ctrl + Alt + F9, o padrão, e 2 é nenhum. O preset vai pelo nome; nome desconhecido vira Plano. `.AJUSTE` traz graves, médios e agudos em décimos de dB e a força em porcentagem, e só aparece quando algo foi mudado. `.DESLIGADA` só aparece nas saídas com a própria chave desligada. Este formato é provisório.

## Presets da pessoa [Implementado]

`%APPDATA%\Afino\meus-presets.txt`, em UTF-8, gravado só pela bandeja. Cada preset começa com o nome entre colchetes, e os filtros usam o mesmo texto do Equalizer APO e do AutoEq:

```text
[Fone da sala]
Filter 1: ON PK Fc 60 Hz Gain 2.5 dB Q 0.7
Filter 2: ON LSC Fc 120 Hz Gain 4 dB Q 0.71
```

- Até 50 presets, com nomes de até 40 letras e 20 filtros cada um. Maiúsculas não diferenciam nomes.
- O pré-ganho não é gravado, porque é sempre calculado.
- Um preset sem sentido é deixado de fora, e os outros continuam valendo. Se o arquivo existir e não puder ser lido, a bandeja não grava por cima.
- O texto foi escolhido no lugar do JSON proposto acima porque o programa já o lê, e dá para copiar os filtros para outros equalizadores.

## Importar texto [Implementado na linha de comando]

O formato paramétrico do Equalizer APO e do AutoEq, lido por `afino::parseText`:

```text
Preamp: -6.2 dB
Filter 1: ON LSC Fc 105 Hz Gain 5.5 dB Q 0.71
Filter 2: ON PK Fc 3200 Hz Gain -2.5 dB Q 2
```

| Texto | Filtro |
| --- | --- |
| `PK`, `PEQ` | Sino |
| `LSC`, `HSC` | Prateleiras |
| `HP`, `HPQ`, `LP`, `LPQ` | Passa-altas e passa-baixas |
| `NO` | Corte estreito. Sem Q, usa 10 |

Linhas `OFF` e comentários são ignorados. O que não for reconhecido, ou passar de 20 bandas, entra na conta de linhas puladas. O número usa ponto decimal.

Exportar, no mesmo texto e em JSON, ainda não tem código.

## O ajuste que o motor recebe [Implementado]

`afino::Settings`, em `src/core/settings.h`: `magic`, `on`, `limiter`, `owned`, `preDb`, `count` e 23 bandas de `kind`, `hz`, `gainDb` e `q`. Os limites estão em [03-audio-engine.md](03-audio-engine.md).
