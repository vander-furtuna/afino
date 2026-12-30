# Testes em outros computadores

Roteiro da etapa 6. O objetivo é descobrir onde o Afino funciona, onde falha e se ele sai sem deixar restos. O teste básico leva uns 20 minutos por computador.

## Que computadores escolher

Três ou quatro bem diferentes valem mais do que dez parecidos. Nesta ordem:

1. **Um que nunca teve programas de desenvolvimento.** Mostra se o instalador leva tudo o que precisa.
2. **Um com som que não seja Realtek,** ou com Dolby, DTS ou outro efeito do fabricante.
3. **Um com caixa ou placa de som USB,** ou som pela TV ou pelo monitor.
4. **Um com fone Bluetooth de outra marca.**
5. **Um usado para jogos,** com os jogos que a pessoa já tem.

Precisa ter processador Intel ou AMD de 64 bits. Prefira o Windows 11, que é o alvo do projeto. O Windows 10 só será anunciado como compatível depois de passar no teste básico num computador real, então um com ele também ajuda.

## Antes de começar

- **Combine com quem é dono do computador.** O teste pede administrador, para o som algumas vezes e pode ligar a chave `DisableProtectedAudioDG`, que afeta programas com som protegido. Desinstalar devolve a chave ao que era.
- **Não teste durante uma chamada ou um trabalho importante.**
- **Crie um ponto de restauração:** menu Iniciar, "Criar um ponto de restauração", botão Criar.
- **Deixe o volume baixo.**

Leve num pendrive a pasta com `Instalar Afino.exe`, `afino-teste.exe` e este roteiro. Copie a pasta para o computador antes de abrir.

## Teste básico

Copie a ficha do fim da página e anote o número de cada passo que falhar.

1. **Foto de antes.** Na pasta, clique com o botão direito, abra o Terminal e rode `.\afino-teste foto antes.txt`. Rode também `.\afino-teste listar` e copie o que aparecer.
2. **Instalar.** Abra `Instalar Afino.exe` e escolha a saída em uso. Se o Windows mostrar um aviso azul, é porque o programa não tem assinatura: "Mais informações" e "Executar assim mesmo". No fim, a janela do Afino deve abrir.
3. **Ouvir.** Toque uma música e troque entre Plano, Mais graves e Menos agudos. O som muda na hora, sem estalos.
4. **Medidores.** No modo Avançado, as barras E e D acompanham a música.
5. **Desligar e ligar.** A chave geral devolve o som original e traz o ajuste de volta. O volume pode subir ao desligar.
6. **Outros programas.** Toque um vídeo no navegador e, se houver, um filme de um serviço por assinatura. Os dois têm som.
7. **Suspender.** Suspenda o computador, volte e toque a música. O ajuste continua.
8. **Reiniciar.** Reinicie, abra o Afino pelo menu Iniciar e toque a música. O ajuste continua.
9. **Desinstalar.** Em Configurações do Windows, Aplicativos, desinstale e marque para apagar as preferências. O som volta ao original.
10. **Foto de depois.** Rode `.\afino-teste foto depois.txt` e `fc.exe antes.txt depois.txt`. O esperado é "nenhuma diferença encontrada". Se aparecer alguma, guarde os dois arquivos: pode ser o driver, e não o Afino.

## Testes extras

Faça só os que combinam com o computador, entre os passos 8 e 9.

- **Bluetooth:** desligue e ligue o fone, e depois entre e saia de uma chamada de teste. O ajuste volta sozinho.
- **USB, TV ou monitor:** use "Escolher saídas de som" no instalador para adicionar a saída. Desconecte, conecte e toque de novo.
- **Efeito do fabricante:** com Dolby, DTS ou parecido ligado, confira se os dois funcionam juntos e se o som não distorce.
- **Dois usuários no Windows:** troque de usuário, volte e toque a música.

## Jogos

- Jogue uns 10 minutos, com o Afino ligado. Confira som, atraso, estalos e o chat de voz.
- Prefira um treino ou uma partida que não valha pontos. **Não há garantia de que um anti-cheat aceite o Afino.**
- Se o jogo reclamar ou não abrir, **não desative o anti-cheat.** Anote a mensagem inteira, desinstale o Afino e tente abrir o jogo de novo.
- Teste, se a pessoa já tiver, um jogo sem anti-cheat e um com.

## Se o som parar

1. Desinstale o Afino em Configurações do Windows, Aplicativos.
2. Se o som não voltar, reinicie o computador e tente desinstalar de novo.
3. Se ainda não voltar, use o ponto de restauração.

Não apague chaves do registro à mão: é nelas que está o caminho de volta. Pare o teste nesse computador e anote o que aconteceu.

## Ficha

Uma por computador. Não anote o nome da pessoa nem o do computador.

```text
Data:
Windows (tecla Windows + R, winver):
Notebook ou PC de mesa, e modelo:
Saída testada, como aparece no listar:
Ligada por (cabo, USB, HDMI, Bluetooth):
Efeito do fabricante (nenhum, Dolby, DTS...):
Outro equalizador instalado:

Passos do teste básico que passaram:
Passos que falharam, e o que apareceu:
Diferenças na foto (passo 10):
Extras feitos:
Jogos (nome, tem anti-cheat, funcionou):
Algo estranho no som:
```

Se algo falhar na instalação, clique em "Ver detalhes" antes de fechar e fotografe a tela.

## Resultados

| Computador e saída | Básico | Extras e jogos | Observações |
| --- | --- | --- | --- |
| PC de Vander, fones Realtek | Passou, sem seguir este roteiro | Um jogo teve som | Detalhes em [11-tests-and-results.md](11-tests-and-results.md) |
| PC de Vander, JBL Tune 780NC por Bluetooth | Som, reinício e remoção passaram | Reconexão e chamada passaram | O motor fica na etapa da mistura |
| Máquina virtual com Windows 10 | Passou, segundo Vander | Todos os testes passaram, sem lista do que foi feito | O ícone de abrir a janela, na bandeja, aparecia como um quadrado. Corrigido, falta conferir lá. O aviso do SmartScreen apareceu, como esperado sem assinatura. O som de uma máquina virtual é simulado, então não conta como outra placa de som |

## Quando a etapa termina

- Pelo menos três computadores diferentes passaram no teste básico, e um deles nunca teve programas de desenvolvimento.
- Em nenhum deles o som ficou parado depois de desinstalar.
- Cada falha virou correção ou uma limitação escrita em [14-risks.md](14-risks.md).
