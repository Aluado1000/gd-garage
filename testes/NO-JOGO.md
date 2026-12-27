# O que testar dentro do jogo

O GitHub testa sozinho o save, as trocas, os idiomas e os pacotes de fotos. O que depende do jogo precisa ser visto por alguém, de preferência numa cópia do emulador com uma cópia do save.

**Menu**
- [ ] Abre com Delete e com RB + ↓: andando, dirigindo, na tela de pausa e no mapa
- [ ] O jogo fica parado com o menu aberto e volta ao fechar
- [ ] As teclas na tela mudam ao usar o controle e o teclado
- [ ] Só com o controle: chamar, trocar, escrever a placa, pesquisar, mudar opções

**Carros**
- [ ] Chamar um carro da rua e um da garagem. Salvar: ele continua no save, uma vez só
- [x] Trocar um carro tunado por outra versão do mesmo modelo: cores, rodas e motor vão junto
- [ ] Trocar um carro tunado por outro modelo: vai o que serve, e o carro aparece inteiro
- [ ] Trocar dois carros e mudar uma placa. Salvar: aparece o aviso de jogo salvo
- [ ] Fechar o jogo: a janela diz o que mudou. Abrir: um aviso por mudança, só na primeira vez
- [ ] Restaurar um original: volta com a pintura, as peças e a placa de antes

**Tunar**
- [ ] Num carro que a oficina do jogo recusa (Marshall): abre o menu da oficina do próprio jogo, sem o aviso TUNAR-07
- [ ] Num carro comum: a lista tem peças de mais de uma oficina. Sem a Ultimate Edition, as de Donks e as pinturas à mão não aparecem; com ela, aparecem
- [ ] O menu da oficina fica aberto até você sair (a 1ª versão tirava o carro depois de 10 s)
- [ ] Oficina pelo menu: tudo a $0, o Pneu Rimbalzo de corrida liberado, a peça entra e o dinheiro não muda
- [x] Oficina aberta pelo menu: comprar uma peça, uma pintura e uma roda. O dinheiro não muda
- [ ] Comet S2 na oficina: entra sem travar (em 27/12 ainda engasgava, a uns 10 quadros por segundo). O registro mostra "entrando" com os quadros lentos
- [ ] Marshall: kit de roda, pintura, envelopamento, janela e pneu sem "Esgotado", e a peça fica no carro depois de sair
- [ ] Depois, numa oficina normal: os preços e as travas voltaram
- [ ] Comprar uma peça, sair: o carro volta para onde estava. Depois, entrar numa oficina normalmente: ela recusa o Marshall como antes

Se a oficina do jogo não abrir (TUNAR-07), na tela do menu:
- [ ] A tela cobre a viagem e o carro aparece dentro de uma oficina, inteiro e no chão. Ao terminar, volta para o mesmo lugar
- [ ] A oficina do jogo não abre a tela dela por cima
- [ ] Volante e bancos: a câmera entra no carro. Rodas, frente, traseira e motor: chega perto, e o capô abre no motor
- [ ] Arrastar com o mouse gira, a rodinha aproxima, e a câmera não atravessa a parede
- [ ] As barras aparecem e batem com as da oficina do jogo no mesmo carro
- [ ] Trocar roda, cor, adesivo e para-choque: a mudança aparece no carro na hora
- [ ] Desfazer tudo devolve o carro como estava
- [ ] Sair, salvar e esperar: aparece o aviso de que a tunagem está gravada no save
- [ ] Abrir o jogo sem o mod: o carro continua tunado
- [ ] Apertar Insert com a oficina aberta: a câmera e o carro voltam ao normal

**Fotos**
- [ ] Na primeira vez, o menu oferece fotografar os seus carros
- [ ] Em Minha garagem, R (Y no controle) pergunta o lugar e fotografa todos os seus carros
- [ ] Mudar o carro na oficina, sair e parar: a foto nova é tirada

**Idiomas**
- [ ] Com o idioma no automático, o menu usa o do jogo
- [ ] Os textos cabem nos botões, e as letras de japonês, coreano, chinês e russo aparecem

**Registro**
- [ ] Juntar os registros cria `logs/para-enviar.txt`, sem o nome do usuário do Windows
