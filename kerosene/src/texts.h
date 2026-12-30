// The texts of the VISE version, without those Kerosene has no use for
#pragma once
#include <cstdint>

struct Texts {
    const char *automatic, *automatic_desc, *nothing, *nothing_desc, *mix, *mix_desc, *movement, *movement_desc, *shortcut, *shortcut_desc;
    const char *prompt, *prompt_nothing, *grouped, *merged, *partial, *stopped, *changed, *failed, *auto_on, *auto_off, *fault;
    // The screen of the bags
    const char *browse, *browse_desc, *closed, *closed_desc, *browse_prompt, *space_key, *bag, *title, *count, *thousands, *open, *tidy, *leave, *choose, *back;
    const char *confirm, *quantity, *take, *least_most, *new_bag, *carried_bag, *hands_full, *two_new, *take_bag, *store, *store_all, *carried_new, *no_room, *full, *empty, *other, *moving;
    const char *stored, *not_stored, *trunk_full, *not_taken, *not_all_taken, *taken_back, *bag_hidden, *screen_failed, *animal, *animals, *game_list, *not_given;
    const char *capacity, *narcotics, *jewelry, *money;
};

inline constexpr Texts ENGLISH = {
    "Tidy trunk automatically",
    "Frees bags, or else puts the same loot together: when you turn this on, when the game starts, and when you put a bag into a trunk that already holds one. There is nothing left to do at the trunk then.",
    "Show \"Nothing to tidy\"",
    "Off: the prompt at the trunk is only there when something can be tidied.",
    "Mix kinds of loot to free a bag",
    "Off: money, narcotics and jewelry are never put together, even if that takes more bags.",
    "Movement",
    "Your character goes through the bags when you tidy an open trunk. Off: only the loot moves.",
    "Controller shortcut",
    "Hold RB and tap D-pad down twice to turn the automatic on or off.",
    "Tidy bags",
    "Nothing to tidy",
    "Same loot put together",
    "Loot packed - bags freed: %d",
    "Loot packed - bags freed: %d. Left alone (size unknown): %s",
    "Stopped early, no loot lost",
    "Loot amount changed! Check your bags before saving.",
    "Bags could not be read",
    "Automatic trunk tidying: ON",
    "Automatic trunk tidying: OFF",
    "Error, mod disabled. Details in ViceHook.log",
    "Manage the bags",
    "X at the open trunk opens a screen instead of the game's list: tidy, move loot between bags, take or store. For when the automatic is off.",
    "Manage the bags with the trunk closed too",
    "Off: the bags can only be managed while the trunk is open, like the game's own list.",
    "Trunk bags", "Space", "Bag %d", "Trunk", "Bags: %d", ",", "Open", "Tidy bags", "Close", "Choose", "Back",
    "Confirm", "Quantity", "Take", "One / most", "New bag", "Carried bag", "Two bags carried", "Two new bags", "Take bag", "Stow bag", "Stow bags",
    "Carried bag + new", "No room", "Full", "The trunk is empty", "Unknown item", "Moving loot...",
    "Your bags are in the trunk.", "Not everything could be stored.", "No room in the trunk.",
    "The loot could not be taken.", "Not all of the loot could be taken.",
    "The bag could not be made. The loot is back in the trunk.",
    "The loot is in a bag you carry, but the bag cannot be seen.",
    "The screen of the bags could not be shown. Is it turned off in Settings > HUD Widgets?",
    "Animal", "Animals: %d", "Press X again: take it from the game's list.", "The animal stays in the trunk.",
    "Capacity", "Narcotics", "Jewelry", "Marked Bills",
};

inline constexpr Texts PORTUGUESE = {
    "Organizar porta-malas automaticamente",
    "Libera bolsas ou, se não der, agrupa os itens iguais: ao ligar, ao iniciar o jogo e ao guardar uma bolsa num porta-malas que já tem outra. Com ele ligado, não há nada a fazer no porta-malas.",
    "Mostrar \"Nada a organizar\"",
    "Desligado: o aviso no porta-malas só aparece quando há algo para organizar.",
    "Misturar tipos para liberar bolsa",
    "Desligado: notas, narcóticos e joias nunca são juntados, mesmo que ocupem mais bolsas.",
    "Animação",
    "O personagem mexe nas bolsas ao organizar com o porta-malas aberto. Desligado: só o saque é movido.",
    "Atalho do controle",
    "Segure RB e toque duas vezes na seta para baixo para ligar ou desligar o automático.",
    "Organizar bolsas",
    "Nada a organizar",
    "Itens iguais agrupados",
    "Saque organizado - bolsas liberadas: %d",
    "Saque organizado - bolsas liberadas: %d. Não movido (tamanho desconhecido): %s",
    "Interrompido antes do fim, nenhum saque perdido",
    "A quantidade de saque mudou! Confira as bolsas antes de salvar.",
    "Não foi possível ler as bolsas",
    "Porta-malas automático: LIGADO",
    "Porta-malas automático: DESLIGADO",
    "Erro, mod desativado. Detalhes em ViceHook.log",
    "Gerenciar as bolsas",
    "O X no porta-malas aberto abre uma tela no lugar da lista do jogo: organizar, mover entre bolsas, pegar ou guardar. Para usar com o automático desligado.",
    "Gerenciar também com o porta-malas fechado",
    "Desligado: só dá para gerenciar as bolsas com o porta-malas aberto, como na lista do próprio jogo.",
    "Bolsas do porta-malas", "Espaço", "Bolsa %d", "Porta-malas", "Bolsas: %d", ".", "Abrir", "Organizar", "Sair", "Escolher", "Voltar",
    "Confirmar", "Quantidade", "Pegar", "Um / máximo", "Nova bolsa", "Na bolsa das costas", "Já tem duas bolsas", "Duas novas bolsas", "Pegar bolsa", "Colocar bolsa", "Colocar bolsas",
    "Bolsa das costas + nova", "Sem espaço", "Cheia", "Porta-malas vazio", "Item desconhecido", "Movendo o saque...",
    "Suas bolsas estão no porta-malas.", "Não foi possível guardar tudo.", "Sem espaço no porta-malas.",
    "Não foi possível pegar o saque.", "Não foi possível pegar todo o saque.",
    "Não foi possível criar a bolsa. O saque voltou para o porta-malas.",
    "O saque está em uma bolsa que você carrega, mas ela não aparece.",
    "Não foi possível mostrar a tela das bolsas. Ela está desligada em Settings > HUD Widgets?",
    "Animal", "Animais: %d", "Aperte X de novo: retire pela lista do jogo.", "O animal continua no porta-malas.",
    "Capacidade", "Narcóticos", "Joias", "Cédulas marcadas",
};

// Several kinds have one name in the game: told apart by what they are worth. $4000, 2000, 1000, 400 and 200.
inline constexpr struct { uint32_t item; const char* name; } KINDS[] = {
    {0x20B875FC, "Marked Bills (large)"}, {0x38AA25DF, "Marked Bills (valuable)"}, {0x0E75D177, "Marked Bills (medium)"},
    {0x4D394EFD, "Marked Bills (small)"}, {0xFAEF2A6A, "Marked Bills (tiny)"}, {0xC7E59BAC, "Jewelry (rare)"},
};
// The words of the game itself
inline constexpr const char* NAMES_PORTUGUESE[][2] = {
    {"Jewelry", "Joia"},
    {"Precious Jewelry", "Joia preciosa"},
    {"Imitation Jewelry", "Joia falsa"},
    {"Necklace", "Colar"},
    {"Gold", "Ouro"},
    {"Marked Bills", "Cédulas marcadas"},
    {"Marked Bills (large)", "Cédulas marcadas (grandes)"},
    {"Marked Bills (valuable)", "Cédulas marcadas (valiosas)"},
    {"Marked Bills (medium)", "Cédulas marcadas (médias)"},
    {"Marked Bills (small)", "Cédulas marcadas (pequenas)"},
    {"Marked Bills (tiny)", "Cédulas marcadas (miúdas)"},
    {"Jewelry (rare)", "Joia (rara)"},
    {"Cash", "Dinheiro"},
    {"Cash Stacks", "Pilhas de dinheiro"},
    {"Cash Cassette", "Cassete de dinheiro"},
    {"Cocaine", "Cocaína"},
    {"Half Brick Cocaine", "Meio tijolo de cocaína"},
    {"Skimmed Brick of Cocaine", "Tijolo de cocaína surrupiado"},
    {"Weed", "Maconha"},
    {"Cannabis Vape Oil", "Óleo de cannabis para vape"},
    {"Pills", "Pílulas"},
    {"Crystal", "Metanfetamina"},
    {"Molly", "MD"},
    {"Shrooms", "Cogumelos"},
    {"Acid", "Ácido"},
    {"Anabolics", "Anabolizantes"},
};
