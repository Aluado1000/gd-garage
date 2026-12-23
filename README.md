<p align="center">
  <img src="imagens/capa.jpg" alt="GD Garage: sua garagem do GTA VI, do seu jeito" width="100%">
</p>

<p align="center">
  Menu de garagem para o modo história do <b>GTA VI</b>, feito em cima do <b>ViceHook</b>.<br>
  Troque os carros guardados, escreva a placa e chame qualquer veículo, tudo com foto.
</p>

<p align="center">
  <b>Roda no VODKA e no Larp More Better.</b> O arquivo é o mesmo para os dois.
</p>

<p align="center">
  <b><a href="#instalar">Instalar</a></b> · <a href="#funções">Funções</a> · <a href="#teclas">Teclas</a> · <a href="#seu-save-e-os-backups">Backups</a> · <a href="CHANGELOG.md">Versões</a> · <a href="#créditos">Créditos</a>
</p>

<p align="center">
  <img src="imagens/minha-garagem.jpg" alt="Aba Minha garagem, com os carros guardados e suas fotos" width="100%">
</p>

## Novo na 1.6.0

- **Roda também no Larp More Better.** O mod descobre sozinho em qual dos dois está e usa o save certo.
- **Colocar na garagem:** escolha o carro que quer pegar, e o menu leva você até a garagem dele.
- **Chamar meu carro** traz o carro de verdade. Para criar uma cópia, use a tecla **C**.
- **Performance no talo:** põe no carro as melhores peças de motor, câmbio, turbo, nitro e freio que o jogo tem para ele.
- **Corrigido:** trocas e placas marcadas que não eram gravadas depois de fechar o jogo.

Tudo o que mudou em cada versão: [CHANGELOG.md](CHANGELOG.md).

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
    ├── LEIA-ME.txt
    └── fotos-padrao-01.pak ... fotos-padrao-12.pak
```

Na primeira vez, o mod abre os pacotes de fotos sozinho. Isso leva alguns segundos.

**Para atualizar:** copie os arquivos novos por cima. Suas fotos, opções e backups continuam lá.

## Funções

### Minha garagem

Mostra os veículos guardados no seu save, com foto, lugar e placa. Escolha um que esteja dentro de uma garagem e troque por qualquer outro do catálogo.

<img src="imagens/troca.jpg" alt="Janela de confirmar a troca" width="100%">

- O carro novo fica na mesma vaga e com a mesma placa.
- As peças e o que estiver no porta-malas do carro antigo se perdem.
- A troca entra **depois que você salva e fecha o jogo**.

### Colocar na garagem

Dentro do seu carro, aperte **G** em Minha garagem, ou escolha a primeira opção em Opções do carro. Aparece a lista dos carros guardados, e você escolhe qual quer pegar.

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

### Chamar meu carro

Traz o seu carro que está na rua, o mesmo que aparece no mapa.

<img src="imagens/chamar-meu-carro.jpg" alt="Aba Chamar meu carro" width="100%">

- **Enter** traz o carro de verdade. Se ele estiver longe, chame a pé: o menu busca, e você aparece dentro dele.
- **C** cria uma cópia, com as peças e a pintura. O original continua onde está.
- Carro guardado só sai da garagem trocando, com a tecla **G**.

### Catálogo

São 593 veículos e versões, separados em 21 pastas: super, esportivos, motos, aviões, helicópteros, barcos, militares e outras. A pasta **Carros extras** tem as versões especiais.

<img src="imagens/catalogo.jpg" alt="Catálogo na pasta Super" width="100%">

- **F** pesquisa pelo nome.
- **Enter** chama o veículo na rua.
- **R** refaz a foto dele.

### Opções do carro

Valem para o veículo em que você está.

<img src="imagens/opcoes-do-carro.jpg" alt="Lista de opções do carro" width="100%">

| Opção | O que faz |
|---|---|
| **Colocar na garagem** | Guarda este carro e pega outro no lugar |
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

### Estúdio de fotos

O mod chama cada veículo, põe a câmera no lugar, ajusta o zoom ao tamanho dele e tira a foto com sol.

<img src="imagens/estudio-de-fotos.jpg" alt="Escolha entre o aeroporto e o lugar atual" width="100%">

- **Aeroporto:** leva você para a pista, tira carros, aviões e pessoas de perto e segura a polícia. No fim, você volta para onde estava.
- **Onde eu estou:** usa o lugar atual. Escolha um ponto aberto e plano.
- **Backspace** para. Depois dá para continuar de onde parou.

### Mudanças marcadas

A lista do que vai entrar quando você fechar o jogo. Dá para cancelar qualquer uma antes disso.

<img src="imagens/mudancas-marcadas.jpg" alt="Lista de mudanças marcadas" width="100%">

## Teclas

| Tecla | O que faz |
|---|---|
| **Delete** | Abre e fecha o menu |
| **Setas** | Movem |
| **Enter** | Escolhe |
| **Q** e **E** | Mudam de aba |
| **P** | Muda a placa, em Minha garagem |
| **G** | Guarda o seu carro e pega outro, em Minha garagem e Chamar meu carro |
| **C** | Cria uma cópia, em Chamar meu carro |
| **F** | Pesquisa, no Catálogo |
| **R** | Refaz a foto, no Catálogo |
| **Backspace** | Volta |

Mouse e controle também funcionam dentro do menu. Para trocar a tecla de abrir, edite `GD Garage/GDGarage.ini`:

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

- **Cargobob:** pode derrubar o jogo ao ser criado. O menu avisa antes, e ele é o único sem foto.
- **"Precisa estar guardado numa garagem":** o carro estava na rua quando você salvou. Guarde, salve e tente de novo.
- **Performance no talo:** nem todo carro tem todas as peças, e o aviso na tela diz quais entraram. O jogo não tem suspensão por nível.
- **Thompson Court:** cabem dois carros nessa garagem, e o jogo decide qual dos dois sai.
- Os carros das edições pagas não estão no catálogo.

### O que já foi testado

- **No Larp More Better, dentro do jogo:** ida até a garagem com a troca de carro, placa e performance.
- **No VODKA, dentro do jogo:** as funções que já existiam até a 1.5.0.
- **Só em simulação, por enquanto:** as novidades da 1.6.0 no VODKA e, nos dois, o disco de freio e buscar um carro que está longe.

Achou um erro? Abra uma [issue](https://github.com/Aluado1000/gd-garage/issues) e mande o arquivo `mods/ViceHook.log`.

## O que tem em cada pasta

| Pasta | Conteúdo |
|---|---|
| [`pronto`](pronto) | O mod, para instalar |
| [`codigo`](codigo) | O código-fonte, em C++ |
| [`imagens`](imagens) | As imagens desta página |

As telas desta página foram geradas pelo código do menu, fora do jogo. A letra pode ser um pouco diferente da que aparece no jogo.

## Créditos

Feito por **[Aluado1000](https://github.com/Aluado1000)**. Menu, estúdio de fotos e editor de placa são do GD Garage.

Usa partes e estudos destes projetos:

- **Save Garage**, (C) 2026 NotHGM, GPL-3.0: dados dos veículos e a lógica de leitura e gravação do save
- **[Kerosene](https://github.com/ACDevkit/Kerosene)**, MIT: criação de veículos ([licença](codigo/spawn/LICENSE-Kerosene.txt))
- **gta6-ps5-to-victory**, de Noamb15, MIT, e **GTA-6-Save-decrypt**, de alfizari: formato do save
- **ViceHook**: a base que carrega o mod

Licença: [GPL-3.0](LICENSE). Projeto de fã, sem ligação com a Rockstar Games.
