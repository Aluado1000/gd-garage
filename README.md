<p align="center">
  <img src="imagens/capa.jpg" alt="GD Garage: sua garagem do GTA VI, do seu jeito" width="100%">
</p>

<p align="center">
  Menu de garagem para o modo história do <b>GTA VI</b>, feito em cima do <b>ViceHook</b>.<br>
  Troque os carros guardados sem perder a tunagem, tune qualquer um na oficina do jogo,<br>
  escreva a placa e chame qualquer veículo, tudo com foto.
</p>

<p align="center">
  <b>Roda no VODKA e no Larp More Better.</b> O arquivo é o mesmo para os dois.
</p>

<p align="center">
  <b><a href="#instalar">Instalar</a></b> · <a href="#funções">Funções</a> · <a href="#teclas">Teclas</a> · <a href="#seu-save-e-os-backups">Backups</a> · <a href="https://github.com/Aluado1000/gd-garage/releases">Versões</a> · <a href="#créditos">Créditos</a>
</p>

<p align="center">
  <img src="imagens/minha-garagem.jpg" alt="Aba Minha garagem, com os carros guardados e suas fotos" width="100%">
</p>

## Instalar

Precisa do GTA VI **1.0.2.1** e do **ViceHook** 0.27 ou mais novo, em um destes dois:

| Onde roda | Pasta `mods` | Save que ele usa |
|---|---|---|
| **VODKA** (usado na 0.8.1) | `mods`, ao lado do `vodka.exe` | O do VODKA |
| **Larp More Better** (usado na 0.8.1) | `mods`, ao lado do `larp-launcher.exe` | O do Larp, na pasta `data` |

Dá para ter os dois instalados. Um nunca mexe no save do outro.

1. Clique em **Code** e depois em **Download ZIP**. Extraia o arquivo.
2. Copie `pronto/GDGarage.asi` para a pasta `mods`.
3. Crie a pasta `mods/GD Garage` e copie para ela **o resto** da pasta `pronto`.
4. Abra o jogo e aperte **Delete**.

```
mods/
├── GDGarage.asi
└── GD Garage/
    ├── GDGarage-Aplicar.exe
    ├── catalogo.txt
    ├── tunagem.txt
    ├── encaixes.txt
    ├── LEIA-ME.txt
    ├── idiomas/
    └── fotos-padrao-01.pak ... fotos-padrao-12.pak
```

Na primeira vez, o mod abre os pacotes de fotos sozinho. Isso leva alguns segundos.

**Para atualizar:** copie os arquivos novos por cima. Suas fotos, opções e backups continuam lá.

## Funções

### Minha garagem

Mostra os seus veículos, com foto, lugar e placa. **Enter** abre as opções de cada um: chamar, trocar, mudar a placa, criar uma cópia, tirar a foto ou restaurar o original. **R** fotografa todos, com a pintura e as peças deles.

**Chamar** traz o carro de verdade, nunca uma cópia:

- **Na rua:** é o mesmo que aparece no mapa.
- **Na garagem:** ele sai da vaga, que fica livre. O menu busca o carro, e você aparece dentro dele.
- Se ele estiver longe ou guardado, chame a pé. Use fora de missão.
- Carro que ainda não é seu de vez (roubado, por exemplo) não pode ser chamado da garagem, porque o jogo deixaria de guardar ele.

**Trocar** põe no lugar qualquer veículo do catálogo:

<img src="imagens/trocar-com-tunagem.jpg" alt="Opções do Comet S2, com Trocar por outro veículo marcado" width="100%">

<img src="imagens/troca.jpg" alt="Janela de confirmar a troca do Comet S2 pela versão de capota rígida" width="100%">

- O carro novo fica na mesma vaga e com a mesma placa.
- O carro antigo fica guardado em `GD Garage/originais`, com as peças, a pintura, a placa e o porta-malas. Dá para trazer ele de volta na aba **Mudanças**.
- A troca entra **depois que você salva e fecha o jogo**.

**A tunagem vai junto.** Pintura, rodas, motor, adesivos e tudo que servir no carro novo:

| Troca | O que acontece |
|---|---|
| Outra versão do mesmo modelo | Vai quase tudo. O que é próprio da versão nova, como o teto, fica o dela |
| Outro modelo | Vão as peças que o jogo aceita nos dois carros. O resto fica de fábrica |

Este é um Comet S2 que virou Comet S2 capota rígida, fotografado pelo mod dentro do jogo. Na troca, 108 mudanças do carro antigo foram junto. Depois ele ainda passou pela oficina:

<img src="imagens/comet-depois.jpg" alt="Comet S2 capota rígida no jogo, com a pintura, as rodas, os para-choques e o aerofólio" width="100%">

### Colocar na garagem

Dentro do seu carro, aperte **G** em Minha garagem, ou escolha a primeira opção em Opções. Aparece a lista dos carros guardados, e você escolhe qual quer pegar.

<img src="imagens/pegar-outro-carro.jpg" alt="Janela para escolher o carro que você quer pegar" width="100%">

- O menu leva você e o carro até a rua em frente à garagem dele.
- **Entre com o carro na garagem.** O seu fica guardado, e o outro vem para a sua mão. Quem faz essa troca é o próprio jogo.
- Você não precisa ter vaga livre.
- Use fora de missão.

### Placa

Em Minha garagem, aperte **P** e escreva. A janela mostra como a placa vai ficar.

<img src="imagens/placa.jpg" alt="Janela para escrever a placa" width="100%">

- Aceita letras, números e espaço, até 8 posições.
- Com até 6, o emblema fica no meio. Com 7 ou 8, o texto fica seguido.
- Fica gravada no carro depois que você salva e fecha o jogo.

### Tunar

O carro vai para a oficina do próprio jogo, com o menu, a câmera e as barras dela. Ela passa a aceitar também os carros que recusa, como o DriveShaft Marshall.

<img src="imagens/tunar.jpg" alt="Opções do Comet S2, com Tunar marcado" width="100%">

- Em Minha garagem, **Enter** no carro e **Tunar**. Se você não estiver dentro, ele vem até você.
- Ou, dentro de qualquer carro parado, em **Opções > Tunar este carro**.
- A lista soma as peças de todas as oficinas comuns do jogo. As das oficinas da Ultimate Edition só aparecem se o jogo disser que você tem a edição.
- As peças presas por corridas ou missões ficam liberadas. Vale só na oficina aberta pelo menu.
- **De graça:** aberta pelo menu, a oficina não cobra as peças. Nas oficinas normais, os preços são os do jogo.
- O carro volta para onde estava quando você termina. Se a oficina do jogo não abrir, aparece a tela de tunagem do GD Garage (TUNAR-07).
- Arraste com o mouse, fora da lista, para girar a câmera; a rodinha aproxima. No controle: analógico direito e gatilhos. **R** devolve a vista da peça.
- Cada peça tem a sua vista: roda, frente, traseira, motor com o capô aberto, volante e bancos por dentro.
- As barras mostram velocidade, aceleração, asfalto, lama e durabilidade, e mudam com a peça que você está olhando.
- Tem rodas, pneus, cores, adesivos, lataria, luzes, vidros, interior e motor. Cada carro mostra só as peças que o jogo tem para ele.
- Ao passar por uma peça ou cor, ela já aparece no carro. **Enter** confirma; voltar sem confirmar devolve a de antes.
- **Setas** movem, **Q** e **E** giram o carro, **Z** aproxima e **Backspace** volta. **Desfazer tudo** devolve o carro como estava ao entrar.
- Salve o jogo para a tunagem ficar. O menu lê o save novo e avisa se ela está lá.
- Num carro que não é seu, a tunagem some junto com ele.

### Catálogo

São 593 veículos e versões, separados em 21 pastas: super, esportivos, motos, aviões, helicópteros, barcos, militares e outras. A pasta **Carros extras** tem as versões especiais.

<img src="imagens/catalogo.jpg" alt="Catálogo na pasta Super" width="100%">

- **F** pesquisa pelo nome.
- **Enter** chama o veículo na rua.
- **R** refaz a foto dele.

### Opções

As primeiras valem para o veículo em que você está.

<img src="imagens/opcoes-do-carro.jpg" alt="Lista de opções do carro" width="100%">

| Opção | O que faz |
|---|---|
| **Colocar na garagem** | Guarda este carro e pega outro no lugar |
| **Tunar este carro** | Abre a oficina do menu para o carro em que você está |
| **Performance no talo** | Troca motor, câmbio, turbo, nitro e disco de freio pelos melhores que o jogo tem para este carro. A pintura, as rodas e a lataria não mudam |
| **Gasolina infinita** | O tanque fica sempre cheio |
| **Carro blindado** | Batida, tiro e explosão não estragam o carro |
| **Conserto automático** | Se estragar, conserta na hora |
| **Pneus que não furam** | Nem com tiro nem com prego |
| **Potência do motor** | Aumenta a força do motor |
| **Velocidade final** | Aumenta o quanto o carro corre |
| **Consertar agora** | Deixa o carro novo |
| **Encher o tanque** | Completa a gasolina |
| **Lavar o carro** | Tira a sujeira |
| **Desvirar o carro** | Põe as rodas no chão |
| **Abrir / Fechar as portas** | Portas, capô e porta-malas |
| **Entrar direto no carro chamado** | Você já aparece dentro dele |
| **Só um carro chamado por vez** | Chamar outro tira o anterior da rua |
| **Tirar o carro chamado** | Some com o último que você chamou |
| **Tirar as fotos que faltam** | Fotografa só o que está sem foto |
| **Refazer todas as fotos** | Tira tudo de novo |
| **Fotografar os meus carros** | Tira a foto de cada carro seu como ele é |
| **Foto nova quando o carro muda** | Depois da oficina, tira a foto do carro quando você para |
| **Idioma do menu** | O do jogo ou outro, entre 13 |
| **Abrir pelo controle** | Os botões que abrem o menu |
| **Registro detalhado** | Anota mais coisas, para investigar um problema |
| **Juntar os registros** | Faz um arquivo só para mandar a quem cuida do mod. O save não vai junto |

### Estúdio de fotos

O mod chama cada veículo, põe a câmera no lugar, ajusta o zoom ao tamanho dele e tira a foto com sol.

<img src="imagens/estudio-de-fotos.jpg" alt="Escolha entre o aeroporto e o lugar atual" width="100%">

- **Aeroporto:** leva você para a pista, tira carros, aviões e pessoas de perto e segura a polícia. No fim, você volta para onde estava.
- **Onde eu estou:** usa o lugar atual. Escolha um ponto aberto e plano.
- **Backspace** para. Depois dá para continuar de onde parou.

### Mudanças

- **Após reiniciar o jogo:** o que vai entrar quando você salvar e fechar o jogo. Dá para cancelar antes disso.
- **Já feitas:** as trocas que aconteceram. **Restaurar original** traz o carro antigo de volta para a mesma vaga.

O mod avisa quando o jogo é salvo e, na primeira vez que ele abre depois, diz qual carro virou qual.

<img src="imagens/mudancas-marcadas.jpg" alt="Lista de mudanças marcadas" width="100%">

## Teclas

| Teclado | Controle | O que faz |
|---|---|---|
| **Delete** | **RB + ↓** | Abre e fecha o menu |
| **Setas** | **Analógico** ou **setas** | Movem |
| **Enter** | **A** | Escolhe. Em Minha garagem, abre as opções do carro |
| **Q** e **E** | **LB** e **RB** | Mudam de aba |
| **G** | **X** | Guarda o seu carro e pega outro, em Minha garagem |
| **R** | **Y** | Fotografa todos os seus carros, em Minha garagem. Refaz a foto, no Catálogo |
| **F** | **X** | Pesquisa, no Catálogo |
| **P** | nas opções do carro | Muda a placa, em Minha garagem |
| **C** | nas opções do carro | Cria uma cópia, em Minha garagem |
| **Backspace** | **B** | Volta |

- As teclas na tela mudam entre teclado e controle conforme o que você usa. O mouse também funciona.
- O jogo fica parado com o menu aberto. O menu também abre na tela de pausa e no mapa, e fechar volta para o jogo.
- No controle, a placa e a pesquisa usam um teclado na tela. Em Opções, dá para mudar os botões que abrem o menu.

Para trocar a tecla de abrir, edite `GD Garage/GDGarage.ini`:

```ini
[teclas]
abrir=DELETE
```

## Seu save e os backups

Trocas e placas mexem no arquivo do save. Por isso:

- O `GDGarage-Aplicar.exe` só trabalha **com o jogo fechado**.
- Antes de cada mudança, ele copia o save para `GD Garage/backups`.
- Depois de gravar, ele confere o resultado. Se algo não bater, o save fica como estava.

**Para voltar um backup:** feche o jogo e copie os arquivos `0` e `1` do backup por cima dos que estão na pasta escrita em `de-onde.txt`.

## Problemas conhecidos

- **Marshall na oficina:** pintura, envelopamento, kit de roda, janela e pneus apareciam como "Esgotado no momento". A correção está na 1.9.0, mas ainda não foi conferida no jogo.
- **Entrada na oficina engasgando:** a imagem trava um pouco por uns 15 segundos, enquanto o jogo leva o carro até a vaga. Depois volta ao normal.
- **Cargobob:** pode derrubar o jogo ao ser criado. O menu avisa antes, e ele é o único sem foto.
- **"Precisa estar guardado numa garagem":** o carro estava na rua quando você salvou. Guarde, salve e tente de novo.
- **Performance no talo:** nem todo carro tem todas as peças, e o aviso na tela diz quais entraram. O jogo não tem suspensão por nível.
- **Thompson Court:** cabem dois carros nessa garagem, e o jogo decide qual dos dois sai.
- **"O jogo não marcou onde está":** o save diz que o carro saiu da vaga, mas não onde ele ficou. Aconteceu com um carro que tinha sido apreendido. O menu não consegue trazer esse carro.
- **Carro no pátio da polícia:** uma vez, em testes, um carro chamado foi parar lá. Não aconteceu de novo, e a causa não foi encontrada.
- **Idiomas:** só o português foi escrito por quem fala. Os outros precisam de revisão.
- Os carros das edições pagas não estão no catálogo.

### O que já foi testado

- **No Larp More Better 0.8.1, com o ViceHook 0.31.0, dentro do jogo:** a 1.7.0, com o controle, e os 13 idiomas na aba Opções.
- **No Larp More Better 0.8.1, com o ViceHook 0.27.0, dentro do jogo:** na 1.8.0, abrir a oficina do jogo com o Growler, o Marshall e o Comet S2, sair e achar a tunagem do Growler e do Comet S2 no save.
- **No mesmo Larp, dentro do jogo, a 1.9.0:** trocar um Comet S2 tunado pela versão de capota rígida, com a tunagem junto, e comprar peças na oficina sem o dinheiro baixar.
- **No VODKA, dentro do jogo:** as funções que já existiam até a 1.5.0.
- **Falta testar no jogo:** a tunagem na troca entre modelos diferentes; o Marshall na oficina da 1.9.0; a 1.8.0 e a 1.9.0 no VODKA; na tela reserva da tunagem, a câmera de cada peça, as barras e as peças novas da lista; a 1.7.0 no VODKA, e a foto nova saindo de uma oficina de verdade. O teste mudou as peças por comando.

Achou um erro? Abra uma [issue](https://github.com/Aluado1000/gd-garage/issues) e mande o arquivo que **Opções > Juntar os registros** cria em `GD Garage/logs`. Se aparecer um código, como `TROCA-02`, escreva junto.

## O que tem em cada pasta

| Pasta | Conteúdo |
|---|---|
| [`pronto`](pronto) | O mod, para instalar |
| [`codigo`](codigo) | O código-fonte, em C++. `codigo/build.sh` compila tudo |
| [`testes`](testes) | Os testes automáticos e a [lista do que testar no jogo](testes/NO-JOGO.md) |
| [`imagens`](imagens) | As imagens desta página |

As telas de Minha garagem, Opções e Mudanças foram tiradas dentro do jogo, na 1.7.0. As outras são da 1.6.0, geradas fora do jogo. As teclas de baixo podem estar diferentes das de hoje.

## Créditos

Feito por **[Aluado1000](https://github.com/Aluado1000)**. Menu, estúdio de fotos e editor de placa são do GD Garage.

Usa partes e estudos destes projetos:

- **Save Garage**, (C) 2026 NotHGM, GPL-3.0: dados dos veículos e a lógica de leitura e gravação do save
- **[Kerosene](https://github.com/ACDevkit/Kerosene)**, MIT: criação de veículos e nomes das peças ([licença](codigo/spawn/LICENSE-Kerosene.txt))
- **gta6-ps5-to-victory**, de Noamb15, MIT, e **GTA-6-Save-decrypt**, de alfizari: formato do save
- **ViceHook**: a base que carrega o mod

Licença: [GPL-3.0](LICENSE). Projeto de fã, sem ligação com a Rockstar Games.
