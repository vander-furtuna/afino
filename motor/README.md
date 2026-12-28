# Motor do Afino

> Esta ferramenta de teste e o app instalado não convivem: remova um antes de instalar o outro. O estado do projeto está em [docs](../docs/README.md).

O motor é uma DLL que o serviço de áudio do Windows carrega na saída de som escolhida. Este é o motor completo, ainda sem janela: o controle é pela linha de comando.

- **Filtros:** até 20 bandas, mais 3 de tom. Sino, prateleira grave e aguda, passa-altas, passa-baixas e corte estreito.
- **Volume:** baixa sozinho o quanto a curva sobe, e um limitador segura os picos em 0 dB, sem atraso.
- **Troca de ajuste:** o som novo entra aos poucos, em 50 ms, sem estalo.
- **Presets:** os 17 da modelagem, com força de 0 a 100% e tom de graves, médios e agudos.

## O que já rodou num Windows

Testado em 28/12/2026, num PC com fones Realtek:

- **Protótipo:** o efeito foi ouvido com streaming de música.
- **Motor completo:** os 17 presets passaram no comando `testar`. No preset Plano, com música, os 10 minutos passaram pelo motor, com 0,038% de um núcleo e memória estável. Um vídeo por assinatura e um jogo também tiveram som. O `remover` tirou tudo o que o motor pôs.

**Falta ouvir os outros presets com música** e a troca de um para outro.

## O que ele muda no Windows

- Copia `motor.dll` para `C:\Program Files\Afino teste`.
- Registra o efeito e o liga à saída de som escolhida. Os efeitos do fabricante continuam.
- Liga a chave `DisableProtectedAudioDG`, porque a DLL ainda não é assinada. Com ela ligada, programas com som protegido podem ficar sem som. Se ela já estava ligada, por exemplo por causa do Equalizer APO, o motor não mexe nela, nem ao remover.
- Guarda o estado anterior e o ajuste em `HKLM\SOFTWARE\AfinoTeste`, para desfazer tudo depois.

## Antes de testar

- Escolha um momento em que você possa ficar sem som e reiniciar.
- Crie um ponto de restauração do Windows.
- Guarde esta pasta até o fim, porque o `afino-teste.exe` é o que desfaz a instalação.
- Comece com o volume baixo. O preset Plano toca mais alto do que os outros.

## Roteiro de teste

Extraia o zip numa pasta nova e abra o Terminal como administrador nela. Pause a música antes de instalar.

1. `.\afino-teste testar`: confere os 17 presets sem instalar nada. Se der FALHOU, pare aqui.
2. `.\afino-teste foto antes.txt`
3. `.\afino-teste listar` e depois `.\afino-teste instalar 4`, com o número dos seus fones. Digite SIM quando ele pedir.
4. Toque uma música e rode `.\afino-teste ouvir`. Compare, com ENTER, estes presets: Grave reforçado, Voz clara, Sala hi-fi 1974 e Volume baixo. Ouça se há estalo ao trocar.
5. Escolha Grave reforçado, saia com S e teste um vídeo de um serviço de assinatura e um jogo. Os dois precisam ter som.
6. `.\afino-teste medir 600`, com o som tocando: 10 minutos de memória e processador.
7. `.\afino-teste remover`
8. `.\afino-teste foto depois.txt` e `fc.exe antes.txt depois.txt`. Pode aparecer a propriedade `{00123682-6AD4-4737-98CC-6092E12453CC},0`: ela também muda sem o motor instalado, e o motor não escreve nela.

## Se algo der errado

1. Rode `.\afino-teste remover`, no Terminal como administrador.
2. Se o som não voltar, reinicie o computador e rode o mesmo comando de novo.
3. Se ainda assim não voltar, use o ponto de restauração.

## O que não é coberto

- Programas em modo exclusivo ou ASIO tocam sem o efeito.
- Só uma saída por vez, por enquanto.
- Só Windows de 64 bits em processador Intel ou AMD.

## Código

| Arquivo | O que faz |
| --- | --- |
| `src/filtros.h` | Filtros, limitador e troca sem estalo. Não depende do Windows |
| `src/ajuste.h` | O ajuste que o motor recebe, com limites conferidos |
| `src/presets.h` | Presets, tom, força e leitura do texto do Equalizer APO e do AutoEq |
| `src/motor.cpp` e `src/apo.h` | A DLL que o Windows carrega |
| `src/ligacao.h` | Memória dividida entre o motor e quem manda o ajuste |
| `src/sistema.h` | Registro, serviço de som e saídas. O instalador usa o mesmo código |
| `src/afino.cpp` | Linha de comando: instalar, ouvir, medir e remover |

## Compilar e testar

Precisa de Python com `ziglang`, `numpy` e `scipy`. Funciona em qualquer sistema.

```sh
./compilar.sh              # gera bin/motor.dll e bin/afino-teste.exe
python3 testes/som.py      # filtros, presets, limitador e trocas
python3 testes/registro.py # instalação e remoção num registro simulado
```

Os ganhos dos presets tradicionais vêm do Android, com licença Apache 2.0. As fórmulas dos filtros vêm do Audio EQ Cookbook, publicado pelo W3C.
