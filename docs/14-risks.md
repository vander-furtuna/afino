# Riscos

| Risco | O que pode acontecer | Como tratar | Situação |
| --- | --- | --- | --- |
| Falha no motor | O som do computador inteiro para. O Windows desativa os efeitos após 10 falhas | Motor mínimo, sem alocar memória ao tocar, com testes automáticos | Feito |
| Áudio protegido | Alguns programas mudam de comportamento ou ficam sem som | Testar os serviços de vídeo usados e explicar na instalação | Um vídeo por assinatura teve som. O texto está no instalador |
| Jogos com anti-cheat | Um jogo pode recusar o efeito. Não há posição oficial de nenhum fabricante | Testar caso a caso, sem prometer compatibilidade. O Vanguard indica o arquivo quando bloqueia algo | Um jogo teve som |
| Atualização do Windows ou do driver | O efeito sai de uma saída | Detectar, avisar na bandeja e reparar com um clique | Código pronto, sem teste no Windows |
| Efeitos do fabricante | Conflito com Realtek, Dolby e parecidos | Manter o efeito original em cadeia | Funcionou com os da Realtek |
| Outro equalizador instalado | Dois ajustes somados | Detectar o Equalizer APO e avisar antes de instalar | O instalador avisa, e o aviso foi visto num computador com ele |
| Bluetooth em chamada | O fone muda de perfil e de taxa | Recalcular os filtros a cada formato | O motor recalcula. Testado com um JBL Tune 780NC em 29/12/2026 |
| Apoio oficial | A Microsoft prevê o efeito no pacote do driver do dispositivo. Anexar a qualquer saída funciona, mas não é suportado | Conferir o uso em cada instalação e ter o reparo | Aceito |
| Som alto de repente | Voltar ao som original aumenta o volume, porque o pré-ganho sai | Igualar o volume ao comparar | Feito ao comparar. Ao desligar e sair, o volume ainda sobe, por decisão |

As fontes estão no [anexo](original-design.md).
