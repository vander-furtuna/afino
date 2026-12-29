# Dados e formatos

## O que cada parte guarda

- **Saída guarda:** identificador do Windows, nome, preset, tom (graves, médios e agudos), força e ligada ou não.
- **Ajustes guardam:** início com o Windows, atalho, comportamento ao fechar e limitador. O tema saiu da lista, porque o app segue o do Windows.

## Preferências da bandeja [em andamento]

`%APPDATA%\Afino\preferencias.txt`, em UTF-8. A gravação vai para um arquivo ao lado, que depois troca de lugar com o antigo.

```text
ligado=1
atalho=0
{GUID DA SAÍDA}=Rock
{GUID DA SAÍDA}.AJUSTE=35;0;-20;100
{GUID DA SAÍDA}.PREGANHO=-35
{GUID DA SAÍDA}.DESLIGADA=1
```

`atalho`: 0 é Ctrl + Alt + E, 1 é Ctrl + Alt + F9, o padrão, e 2 é nenhum. O preset vai pelo nome; nome desconhecido vira Plano. `.AJUSTE` traz graves, médios e agudos em décimos de dB e a força em porcentagem, e só aparece quando algo foi mudado. `.PREGANHO` traz o valor manual em décimos de dB, e só aparece quando o automático está desligado. `.DESLIGADA` só aparece nas saídas com a própria chave desligada. Este formato é provisório.

## Presets da pessoa [Implementado]

`%APPDATA%\Afino\meus-presets.txt`, em UTF-8, gravado só pela bandeja. Cada preset começa com o nome entre colchetes, e os filtros usam o mesmo texto do Equalizer APO e do AutoEq:

```text
[Fone da sala]
Filter 1: ON PK Fc 60 Hz Gain 2.5 dB Q 0.7
Filter 2: ON LSC Fc 120 Hz Gain 4 dB Q 0.71
```

- Até 50 presets, com nomes de até 40 letras e 20 filtros cada um. Maiúsculas não diferenciam nomes.
- O pré-ganho não é gravado no preset, porque é calculado. O manual fica com a saída.
- Um preset sem sentido é deixado de fora, e os outros continuam valendo. Se o arquivo existir e não puder ser lido, a bandeja não grava por cima.
- O texto foi escolhido no lugar do JSON, que estava na proposta original, porque o programa já o lê, e dá para copiar os filtros para outros equalizadores.

## Arquivo de preset [Implementado]

"Importar" e "Exportar", na tela de presets, usam o formato paramétrico do Equalizer APO e do AutoEq. As regras estão em `src/application/preset_file.h`, e a leitura é de `afino::parseText`:

```text
# Afino: Meu fone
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

**Ao importar:**

- O nome vem da linha `# Afino:` ou do nome do arquivo, sem o final " ParametricEQ" do AutoEq. Se já existir, o Afino sugere um nome livre. A pessoa pode mudar antes de confirmar.
- A janela avisa quantas linhas ficaram de fora, quantos filtros passavam dos limites e se o arquivo separa os canais.
- O `Preamp` do arquivo não é usado, porque o Afino calcula o seu.
- São aceitos arquivos de até 1 MB, em UTF-8, UTF-16 ou na codificação antiga do Windows.

**Ao exportar:** o `Preamp` é arredondado para baixo, em décimos, para outro equalizador não distorcer. Os presets do Afino também podem ser exportados, menos o Plano, que não tem filtros.

Só há o texto, sem JSON: ele guarda tudo o que um preset tem hoje e abre em outros equalizadores.

## O ajuste que o motor recebe [Implementado]

`afino::Settings`, em `src/core/settings.h`: `magic`, `on`, `limiter`, `owned`, `preDb`, `count` e 23 bandas de `kind`, `hz`, `gainDb` e `q`. Os limites estão em [03-audio-engine.md](03-audio-engine.md).
