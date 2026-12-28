# Protótipo do motor do Afino, versão 2

Segunda prova do motor de áudio. O efeito agora é impossível de não notar: o som fica abafado, sem agudos, como se viesse de outro cômodo. Ele só abaixa o som, nunca aumenta. Não tem janela.

A versão 1 instalou e saiu sem deixar restos, mas não deu para saber se o Windows usou o motor. Esta versão confere isso sozinha durante a instalação. Ela ainda não rodou em nenhum Windows. A instalação e a remoção passaram numa simulação do registro feita fora dele.

## O que ele muda no Windows

- Copia `motor.dll` para `C:\Program Files\EqualizadorPrototipo`.
- Registra o efeito e o liga à saída de som escolhida. Se o Windows não usar o motor numa etapa, a instalação desfaz e tenta a seguinte. Se nenhuma servir, ela devolve tudo.
- Liga a chave `DisableProtectedAudioDG`, porque a DLL ainda não é assinada. Com ela ligada, programas com som protegido podem ficar sem som.
- Guarda o estado anterior em `HKLM\SOFTWARE\EqualizadorPrototipo`, para desfazer tudo depois.

## Antes de testar no seu PC

- Escolha um momento em que você possa ficar sem som e reiniciar. Feche chamadas, jogos e gravações.
- Crie um ponto de restauração: no menu Iniciar, procure "Criar ponto de restauração", confira se a proteção está ligada no disco C: e clique em Criar.
- Guarde esta pasta até o fim. O `prototipo.exe` é o que desfaz a instalação.
- Comece com o volume baixo.
- Não deixe o protótipo instalado depois do teste. Ele é só uma prova.

## Roteiro de teste

Extraia o zip numa pasta nova e abra o Terminal como administrador nela. Pause a música antes de instalar.

1. `.\prototipo foto antes.txt`
2. `.\prototipo instalar 4`: 4 é o número dos fones na sua lista. Confira com `.\prototipo listar` se você trocou algum aparelho. Digite SIM quando ele pedir. O som para algumas vezes, por até um minuto.
3. Toque uma música e rode `.\prototipo estado`: mostra se o motor está recebendo som.
4. `.\prototipo comparar`: ENTER troca entre abafado e original. S sai.
5. `.\prototipo remover`
6. `.\prototipo foto depois.txt` e `fc.exe antes.txt depois.txt`

Se a instalação disser que nenhuma etapa funcionou, ela já desfez tudo. Mande a saída mesmo assim: ela diz o que falhou.

`.\prototipo testar` confere os filtros sem instalar nada, e `.\prototipo medir` mede memória e processador por um minuto.

## Se algo der errado

1. Rode `.\prototipo remover`, no Terminal como administrador.
2. Se o som não voltar, reinicie o computador e rode o mesmo comando de novo.
3. Se ainda assim não voltar, use o ponto de restauração.

## O que não é coberto

- Programas em modo exclusivo ou ASIO tocam sem o efeito.
- Saídas em que o fabricante já usa a etapa final são recusadas.
- Só Windows de 64 bits em processador Intel ou AMD.

## Compilar

`./compilar.sh`, com Python e o pacote `ziglang` instalados. Gera os arquivos em `bin`.

## Se preferir uma máquina virtual

Você precisa de uns 8 GB de RAM livres no total do computador e de espaço em disco. A máquina virtual usa 4 GB de RAM e um disco de até 64 GB, que só ocupa o que for usado.

1. Baixe e instale o VirtualBox: https://www.oracle.com/virtualization/technologies/vm/downloads/virtualbox-downloads.html
2. Baixe a ISO de avaliação do Windows 11 Enterprise, 64 bits: https://www.microsoft.com/pt-br/evalcenter/download-windows-11-enterprise. Ela vale 90 dias, não pede chave e pede um cadastro.
3. No VirtualBox, clique em Novo e escolha a ISO. Desmarque a instalação automática (unattended), porque ela pede uma chave.
4. Dê 4 GB de RAM ou mais, 2 processadores, 64 GB de disco e marque EFI.
5. Antes de iniciar, abra Configurações. Em Sistema, confira TPM 2.0 e Secure Boot. Em Áudio, escolha Intel HD Audio e marque a saída de áudio.
6. Inicie e instale o Windows. Toque um vídeo para confirmar que sai som.
7. No menu Dispositivos, insira a imagem dos Adicionais para Convidado, instale e reinicie. Depois ligue Arrastar e Soltar, de hospedeiro para convidado, e arraste o zip para a máquina.
8. No menu Máquina, crie um snapshot com o nome "antes do motor". Para voltar atrás, desligue a máquina, abra Snapshots e clique em Restaurar.

Os nomes dos botões podem mudar um pouco conforme a versão e o idioma.
