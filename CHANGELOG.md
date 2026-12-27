# Versões do GD Garage

## 1.9.0 (27/12/2026)
**Adicionado**
- Trocar um carro por outro leva a tunagem: pintura, rodas, motor, adesivos e o resto que servir no carro novo. O que não serve fica de fora, e o carro novo sai de fábrica nessas partes.
- Entre versões do mesmo modelo vai tudo, menos o que é daquela versão. Exemplo: um Comet S2 que vira a versão de teto de outra cor fica com o teto dela.
- Arquivo novo na pasta GD Garage: `encaixes.txt`, com as peças que servem em cada modelo.

**Corrigido**
- A oficina aberta pelo menu mostrava as peças como grátis, mas o jogo cobrava. Agora a compra não desconta. Conferido no jogo com o Comet S2.
- "Esgotado no momento" no DriveShaft Marshall: a compra também passa a aceitar as peças liberadas, e não só a tela. Ainda não foi conferido no jogo.

**Mudou**
- O registro anota a entrada do carro na oficina, as compras e o motivo de uma compra recusada.
- Página do GitHub com telas novas do menu.

**Problemas conhecidos**
- A imagem engasga por uns 15 segundos enquanto o jogo leva o carro até a vaga da oficina. O menu ficou mais leve nessa hora, mas isso não resolveu.

## 1.8.0 (27/12/2026)
**Adicionado**
- Tunar: abre a oficina do próprio jogo para qualquer carro seu, até os que ela não aceita. Se ela não abrir, há uma tela de tunagem do menu. Rodas, pneus, cores, adesivos, lataria, luzes, vidros, interior e motor.
- O carro volta para onde estava no fim. Na tela do menu: câmera com o mouse, uma vista para cada peça e por dentro do carro no volante e nos bancos.
- Barras de velocidade, aceleração, asfalto, lama e durabilidade, com os números do próprio jogo.
- A lista junta as peças que o carro aceita em todas as oficinas comuns do jogo. As das oficinas da Ultimate Edition só aparecem para quem tem a edição.
- Na oficina aberta pelo menu, as peças presas por corridas ou missões ficam liberadas. Vale só ali: nas oficinas normais nada muda. O que é de edição paga continua dependendo da edição.
- Desfazer tudo: o carro volta a ser como estava ao entrar.
- Depois que você salva, o menu lê o save e avisa se a tunagem ficou gravada.
- Arquivo novo na pasta GD Garage: `tunagem.txt`, com as peças de cada carro.

**Problemas conhecidos**
- A oficina aberta pelo menu mostra os preços como grátis, mas o jogo ainda cobra as peças. Salve antes de tunar.
- DriveShaft Marshall: pintura, envelopamento, kit de roda, janela e pneus apareciam como "Esgotado no momento". Esta versão traz uma correção que ainda não foi conferida no jogo.
- Alguns carros podem entrar travando na oficina. Aconteceu com o Comet S2.

## 1.7.0 (23/12/2026)
**Adicionado**
- Chamar um carro que está na garagem: ele sai da vaga e vem até você.
- Restaurar o carro original depois de uma troca, com as peças, a pintura e a placa de antes. Fica na aba Mudanças.
- Foto de cada carro seu como ele é. Depois de sair da oficina com o carro diferente, a foto nova é tirada sozinha quando você para.
- Aviso quando o jogo é salvo com uma mudança marcada, e um aviso para cada mudança na primeira vez que o jogo abre depois dela.
- 13 idiomas: os mesmos do jogo, com o do jogo como padrão. As traduções ainda precisam da revisão de quem fala cada língua.
- Botão em Minha garagem para fotografar todos os seus carros (R no teclado, Y no controle).
- Controle para tudo: abrir o menu (RB + ↓, dá para mudar), escrever placa e pesquisar com um teclado na tela.
- Registro próprio, em `GD Garage/logs`, com um código para cada falha e a opção de juntar tudo num arquivo.
- Testes automáticos do save, das trocas, dos idiomas e das fotos, rodados pelo GitHub Actions.

**Mudou**
- Minha garagem e Chamar meu carro viraram uma aba só.
- O jogo fica parado com o menu aberto, e o menu também abre na tela de pausa e no mapa. Fechar o menu volta para o jogo.
- As teclas mostradas na tela mudam entre teclado e controle conforme o que você usa.

**Corrigido**
- Refazer uma foto que já apareceu no menu não funcionava, porque o arquivo antigo estava em uso.
- Um carro novo podia receber o mesmo número do carro que saiu do save.
- Se uma mudança era recusada e a gravação falhava depois, todas as mudanças marcadas se perdiam.
- Com a janela de resultado ainda aberta, a troca seguinte não era feita.

## 1.6.0 (23/12/2026)
**Adicionado**
- Suporte ao Larp More Better, com o mesmo arquivo do VODKA. Cada um usa só o próprio save.
- Colocar na garagem: escolhe com foto o carro que você quer pegar e leva você até a garagem dele (tecla G ou Opções do carro).
- Pontos de parada em frente a 15 garagens, na rua ou no beco, conferidos no mapa. A tela fica coberta durante a viagem.
- Performance no talo: motor, câmbio, turbo, nitro e disco de freio esportivo no melhor que o jogo tem para o carro.
- Tecla C em Chamar meu carro, para criar uma cópia.

**Mudou**
- Chamar meu carro agora traz o carro de verdade. Antes criava uma cópia.

**Corrigido**
- Trocas e placas marcadas podiam não ser gravadas: o programa que grava fechava junto com o jogo.
- No Larp More Better, o backup parava porque o save tem um arquivo a menos.
- A placa vazia do jogo aparecia como "BOB RU".

## 1.5.0 (23/12/2026)
**Adicionado**
- 592 fotos já vêm com o mod, em pacotes que ele abre sozinho. Foto que você já tirou nunca é trocada.
- Página do projeto com imagens e explicação de cada função.

**Corrigido**
- O aviso de baixo cobria a tecla Delete no Catálogo.
- O carro antigo aparecia sem foto em Mudanças marcadas.

## 1.4.1 (22/12/2026)
**Corrigido**
- Textos fora do centro no aviso do canto, abas, botões, teclas, listas e janela da placa.
- Foto desalinhada na lista de mudanças marcadas.

## 1.4.0 (22/12/2026)
**Adicionado**
- Aviso do canto com o mesmo visual do menu.
- Cargobob de volta ao catálogo, sem foto, com aviso antes de chamar.

**Problema conhecido**
- O Cargobob pode derrubar o jogo ao ser criado.

## 1.3.0 (22/12/2026)
**Adicionado**
- Escolha do texto da placa, gravado no save.

**Mudou**
- "Trocas marcadas" virou "Mudanças marcadas".

## 1.2.0
**Adicionado**
- Estúdio de fotos com câmera fixa, zoom pelo tamanho, sol e volta do clima.
- Escolha entre aeroporto e o lugar atual.

**Corrigido**
- Depois de uma queda durante as fotos, o veículo que caiu vai para o fim da fila.

## 1.1.0
**Adicionado**
- Opções do carro, busca e pasta de carros extras.
- Chamar um carro da própria garagem.

**Mudou**
- O menu abre no Delete.

## 1.0.0
- Primeira versão: troca de veículos da garagem, com backup do save.
