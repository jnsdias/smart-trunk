# Smart Trunk

*[English](README.md)*

Mod para GTA VI que organiza as bolsas de saque no porta-malas. Fique atrás do carro, aperte um botão, e o saque é juntado no menor número de bolsas possível.

![Quatro bolsas viram três](docs/demo.gif)

[Ver o vídeo](https://youtu.be/czDaM5QHbqg)

- Sem capacidade extra e sem itens grátis: só organiza o que você já tem.
- Funciona no carro atual dos dois personagens, com o porta-malas aberto ou fechado.
- **Organizar bolsas** acende quando dá para liberar uma bolsa. Quando não dá, o aviso fica apagado, diz **Nada a organizar**, e nada é movido.
- Notas, narcóticos e joias ficam separados, a não ser que misturar libere uma bolsa.
- Nunca move saque de um carro para outro nem mexe nas bolsas que você carrega.
- Em português se o jogo estiver em português. Senão, em inglês.

## Quando ele organiza?

Só quando o saque cabe em menos bolsas do que você tem:

| Bolsas no porta-malas | Resultado |
|---|---|
| 30% + 40% | 1 bolsa |
| 60% + 75% | Nada a organizar |
| 75% + 75% + 50% | 2 bolsas |
| 75% + 75% + 75% | Nada a organizar |
| 75% + 75% + 75% + 75% | 3 bolsas |

Os itens não podem ser divididos, então um encaixe muito justo pode não dar certo.

## Requisitos

- GTA VI **1.0.2.1**
- Um destes carregadores de mods:
  - [VISE](https://github.com/letilav0/VISE) (testado com a 1.0.0 e a 1.1.0)
  - [Kerosene](https://github.com/ACDevkit/Kerosene) 0.15.0 (testado apenas no LarpMoreBetter)

As duas versões funcionam no LarpMoreBetter 0.8 e 0.9. Na 0.9, use o Smart Trunk 1.1.1 ou mais novo.

## Instalação

Instale apenas uma das duas versões.

### VISE

Baixe `smart_trunk-1.1.2.zip` no [VISE Mods](https://vise.website/mod/smart-trunk) ou na [página de releases](https://github.com/jnsdias/smart-trunk/releases/latest).

**Manual:** extraia o zip na pasta onde fica a pasta `scripts` do VISE, para que o arquivo fique em `scripts/smart_trunk.luau`. No LarpMoreBetter 0.8, é a pasta `bin`. No 0.9, pode ser a pasta principal, ao lado do `larp.exe`.

**Com o VISE Manager:** instale pelo [VISE Mods](https://vise.website/mod/smart-trunk) para receber aviso de versões novas, ou arraste o zip para a página **Mods**.

Para desinstalar, apague `scripts/smart_trunk.luau`.

### Kerosene

Baixe `SmartTrunk-Kerosene-1.1.2.zip` na [página de releases](https://github.com/jnsdias/smart-trunk/releases/latest) e extraia `SmartTrunk.asi` na sua pasta `mods`, ao lado do `Kerosene.asi`.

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
| Mostrar "Nada a organizar" | Ligado | Desligado: o aviso só aparece quando há algo para organizar |
| Misturar tipos para liberar bolsa | Ligado | Desligado: tipos diferentes nunca são juntados |
| Animação | Ligado | O personagem mexe nas bolsas se o porta-malas estiver aberto |
| Atalho do controle | Ligado | O atalho do modo automático |

## Bom saber

- Salve o jogo antes de usar pela primeira vez.
- Em outras versões do jogo, o mod pode não reconhecer seus carros atuais. Nesse caso, entre no carro uma vez e guarde ou pegue uma bolsa uma vez para o aviso aparecer.
- Saque de um tipo que o mod não conhece fica onde está.
- Se o aviso não aparecer atrás do carro depois de recarregar os addons do Kerosene, carregue o save de novo.
- Se algo der errado, os detalhes ficam em `vise.log` (VISE) ou `ViceHook.log` (Kerosene).

## Créditos

- Ideia e mod: Jonas
- Código do inventário e tamanhos dos itens adaptados do [Merge Da Bags](https://github.com/NaveeleaL/VItamins) 1.0.4, de NaveeleaL (MIT)
- Estrutura do inventário: addon Stash Bag, de Maxello1, e [Kerosene](https://github.com/ACDevkit/Kerosene), de ACDevkit (MIT)

[Licença MIT](LICENSE). Projeto não oficial, sem ligação com a Rockstar Games ou a Take-Two.
