# Smart Trunk

*[English](README.md)*

Mod para GTA VI que organiza as bolsas de saque no porta-malas. Fique atrás do carro, aperte um botão, e o saque é juntado no menor número de bolsas possível.

![Quatro bolsas viram duas, depois o saque é movido à mão](docs/demo.gif)

[Ver o vídeo](https://youtu.be/UN6CYod2qcA)

- Sem capacidade extra e sem itens grátis: só organiza o que você já tem.
- Funciona no carro atual dos dois personagens, com o porta-malas aberto ou fechado.
- Se não der para liberar uma bolsa, os itens iguais são agrupados.
- **Organizar bolsas** acende quando há algo a fazer. Quando não há, o aviso fica apagado e diz **Nada a organizar**.
- Notas, narcóticos e joias ficam separados, a não ser que misturar libere uma bolsa.
- Nunca move saque de um carro para outro. Só mexe nas bolsas que você carrega se você mesmo as guardar pela tela abaixo.
- Opcional: uma tela para gerenciar as bolsas à mão.
- Em português se o jogo estiver em português. Senão, em inglês.

## Três formas de usar

| | No porta-malas | No menu |
|---|---|---|
| Um botão (padrão) | Aperte **Organizar bolsas** | Como vem instalado |
| Automático | Nada a fazer, não aparece aviso | Ligue **Organizar porta-malas automaticamente** |
| À mão | Uma tela com todas as bolsas | Ligue **Gerenciar as bolsas**, com o automático desligado |

O menu só mostra as opções que valem para a forma escolhida.

## Gerenciar as bolsas à mão

Desligado por padrão. Ligue **Gerenciar as bolsas** no menu, abra o porta-malas e aperte o botão da lista do próprio jogo (**X**, **Quadrado** ou **Espaço**). No lugar dela, abre uma tela em que você pode:

- Ver o que há em cada bolsa, quanto está cheia e quanto vale, com as imagens do próprio jogo para as bolsas, os itens e os animais.
- Mover saque de uma bolsa para outra, na quantidade que quiser.
- Pegar uma bolsa inteira ou só parte do saque. Ele vai para uma bolsa que você carrega ou para uma nova. O limite continua sendo de duas bolsas.
- Colocar no porta-malas as bolsas que você carrega, mesmo que ele esteja vazio.
- Organizar tudo com um botão. Se não der para liberar uma bolsa, os itens iguais são agrupados.
- Ver os animais que você caçou e tirá-los do porta-malas. Com um animal nas mãos, o botão continua sendo do jogo, e você o guarda como sempre. O mesmo vale para uma pessoa desacordada: o botão coloca e retira, como sem o mod.

Não há animação: a bolsa ou o animal simplesmente aparece no personagem.

Com o **VISE**, o jogo roda a 1% da velocidade normal enquanto você olha as bolsas. A velocidade anterior volta durante a transferência do saque, ao pegar ou guardar bolsas e ao fechar a tela.

| Ação | Xbox | PlayStation | Teclado | Mouse |
|---|---|---|---|---|
| Escolher | **Direcional** | **Direcional** | **Setas** | Mover |
| Abrir, confirmar | **A** | **X** | **Enter** | Clique esquerdo |
| Voltar, sair | **B** | **Círculo** | **Esc** | Clique direito |
| Pegar a bolsa | **X** | **Quadrado** | **Espaço** | Clicar na legenda |
| Organizar | **Y** | **Triângulo** | **F** | Clicar na legenda |
| Colocar as suas bolsas | **RB** | **R1** | **E** | Clicar na legenda |
| Quantidade: um, máximo | **LB**, **RB** | **L1**, **R1** | **Q**, **E** | Clicar na legenda |

## Quando ele organiza?

Uma bolsa é liberada quando o saque cabe em menos bolsas do que você tem:

| Bolsas no porta-malas | Resultado |
|---|---|
| 30% + 40% | 1 bolsa |
| 60% + 75% | Continuam 2 bolsas |
| 75% + 75% + 50% | 2 bolsas |
| 75% + 75% + 75% | Continuam 3 bolsas |
| 75% + 75% + 75% + 75% | 3 bolsas |

Os itens não podem ser divididos, então um encaixe muito justo pode não dar certo. Se o número de bolsas não mudar, os itens espalhados por várias bolsas são agrupados.

## Requisitos

- GTA VI **1.0.2.1**
- Um destes carregadores de mods:
  - [VISE](https://github.com/letilav0/VISE) (testado com a 1.0.0 e a 1.1.0)
  - [Kerosene](https://github.com/ACDevkit/Kerosene) 0.15.0 (testado apenas no LarpMoreBetter)

As duas versões funcionam no LarpMoreBetter 0.8 e 0.9. Na 0.9, use o Smart Trunk 1.1.1 ou mais novo.

## Instalação

Instale apenas uma das duas versões.

### VISE

Baixe `smart_trunk-1.3.0.zip` no [VISE Mods](https://vise.website/mod/smart-trunk) ou na [página de releases](https://github.com/jnsdias/smart-trunk/releases/latest).

**Manual:** extraia o zip na pasta onde fica a pasta `scripts` do VISE, para que o arquivo fique em `scripts/smart_trunk.luau`. No LarpMoreBetter 0.8, é a pasta `bin`. No 0.9, pode ser a pasta principal, ao lado do `larp.exe`.

**Com o VISE Manager:** instale pelo [VISE Mods](https://vise.website/mod/smart-trunk) para receber aviso de versões novas, ou arraste o zip para a página **Mods**.

Para desinstalar, apague `scripts/smart_trunk.luau`.

### Kerosene

Baixe `SmartTrunk-Kerosene-1.3.0.zip` na [página de releases](https://github.com/jnsdias/smart-trunk/releases/latest) e extraia `SmartTrunk.asi` na sua pasta `mods`, ao lado do `Kerosene.asi`.

**Pelo jogo:** instale pelo [Workshop do Kerosene](https://kerosene.gg/workshop/addons/smart-trunk/) (**Main Menu > Workshop**), que também mantém o mod atualizado.

Para desinstalar, apague `SmartTrunk.asi`.

## Controles

| Ação | Xbox | PlayStation | Teclado |
|---|---|---|---|
| Organizar o porta-malas à sua frente | **A** | **X** | **Shift** |
| Ligar ou desligar o automático | Segure **RB** e toque duas vezes na **seta para baixo** | Segure **R1** e toque duas vezes na **seta para baixo** | No menu |

## Opções

No menu do VISE, em **Extensions > Smart Trunk**, ou no menu do Kerosene, em **Addons > Smart Trunk**:

| Opção | Padrão | |
|---|---|---|
| Organizar porta-malas automaticamente | Desligado | Organiza todos os porta-malas ao ligar e ao iniciar o jogo, e um porta-malas sempre que você guarda uma bolsa nele |
| Gerenciar as bolsas | Desligado | A tela descrita acima. Só com o automático desligado |
| Gerenciar também com o porta-malas fechado | Desligado | Acrescenta um aviso próprio quando o porta-malas está fechado. Só com a tela ligada |
| Mostrar "Nada a organizar" | Ligado | Desligado: o aviso só aparece quando há algo para organizar. O automático e a tela não usam |
| Animação | Ligado | O personagem mexe nas bolsas se o porta-malas estiver aberto. O automático e a tela não usam |
| Misturar tipos para liberar bolsa | Ligado | Desligado: tipos diferentes nunca são juntados |
| Atalho do controle | Ligado | O atalho do modo automático |

## Bom saber

- Salve o jogo antes de usar pela primeira vez.
- Em outras versões do jogo, o mod pode não reconhecer seus carros atuais. Nesse caso, entre no carro uma vez e guarde ou pegue uma bolsa uma vez para o aviso aparecer.
- Saque de um tipo que o mod não conhece fica onde está.
- A segunda bolsa vai na mão, como no jogo, e pode cair se você for atacado.
- Se o aviso não aparecer atrás do carro depois de recarregar os addons do Kerosene, carregue o save de novo.
- Se algo der errado, os detalhes ficam em `vise.log` (VISE) ou `ViceHook.log` (Kerosene).

## Créditos

- Ideia e mod: Jonas
- Código do inventário e tamanhos dos itens adaptados do [Merge Da Bags](https://github.com/NaveeleaL/VItamins) 1.0.4, de NaveeleaL (MIT)
- Criação de bolsa com base no Real Garages VI, de korpsicle (MIT), e bolsa no personagem com base no ViceNET, de trevaun23 (MIT)
- Na versão do VISE, a tela é desenhada com o UI kit que vem com o [VISE](https://github.com/letilav0/VISE)
- Qual imagem do jogo pertence a cada item: lista de [afkarxyz](https://github.com/afkarxyz), do Kerosene (MIT). As imagens são carregadas do seu próprio jogo e não fazem parte do mod
- Estrutura do inventário: addon Stash Bag, de Maxello1, e [Kerosene](https://github.com/ACDevkit/Kerosene), de ACDevkit (MIT)

[Licença MIT](LICENSE). Projeto não oficial, sem ligação com a Rockstar Games ou a Take-Two.
