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

## Requisitos

- GTA VI **1.0.2.1**
- [VISE](https://github.com/letilav0/VISE) (testado com a 1.0.0)

## Instalação

Baixe `smart_trunk-1.0.1.zip` no [VISE Mods](https://vise.website/mod/smart-trunk) ou na [página de releases](https://github.com/jnsdias/smart-trunk/releases/latest).

**Manual:** extraia o zip na pasta onde fica a pasta `scripts` do VISE, para que o arquivo fique em `scripts/smart_trunk.luau`. No LarpMoreBetter, é a pasta `bin`.

**Com o VISE Manager:** instale pelo [VISE Mods](https://vise.website/mod/smart-trunk) para receber aviso de versões novas, ou arraste o zip para a página **Mods**.

Para desinstalar, apague `scripts/smart_trunk.luau`.

## Controles

| Ação | Xbox | PlayStation | Teclado |
|---|---|---|---|
| Organizar o porta-malas à sua frente | **A** | **X** | **Shift** |
| Ligar ou desligar o automático | Segure **RB** e toque duas vezes na **seta para baixo** | Segure **R1** e toque duas vezes na **seta para baixo** | No menu do VISE |

## Opções

No menu do VISE, em **Extensions > Smart Trunk**:

| Opção | Padrão | |
|---|---|---|
| Organizar porta-malas automaticamente | Desligado | Organiza quando você guarda uma bolsa num porta-malas que já tem outra, e todos os porta-malas ao ligar |
| Mostrar "Nada a organizar" | Ligado | Desligado: o aviso só aparece quando há algo para organizar |
| Misturar tipos para liberar bolsa | Ligado | Desligado: tipos diferentes nunca são juntados |
| Animação | Ligado | O personagem mexe nas bolsas se o porta-malas estiver aberto |
| Atalho do controle | Ligado | O atalho do modo automático |

## Bom saber

- Salve o jogo antes de usar pela primeira vez.
- Em outras versões do jogo, o mod pode não reconhecer seus carros atuais. Nesse caso, entre no carro uma vez e guarde ou pegue uma bolsa uma vez para o aviso aparecer.
- Saque de um tipo que o mod não conhece fica onde está.
- Se algo der errado, os detalhes ficam em `vise.log`.

## Créditos

- Ideia e mod: Jonas
- Código do inventário e tamanhos dos itens adaptados do [Merge Da Bags](https://github.com/NaveeleaL/VItamins) 1.0.4, de NaveeleaL (MIT)
- Estrutura do inventário: addon Stash Bag, de Maxello1, e [Kerosene](https://github.com/ACDevkit/Kerosene), de ACDevkit (MIT)

[Licença MIT](LICENSE). Projeto não oficial, sem ligação com a Rockstar Games ou a Take-Two.
