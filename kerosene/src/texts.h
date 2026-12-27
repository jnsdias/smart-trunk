// The texts of the VISE version, without those Kerosene has no use for
#pragma once

struct Texts {
    const char *automatic, *automatic_desc, *nothing, *nothing_desc, *mix, *mix_desc, *movement, *movement_desc, *shortcut, *shortcut_desc;
    const char *prompt, *prompt_nothing, *merged, *partial, *stopped, *changed, *failed, *auto_on, *auto_off, *fault;
};

inline constexpr Texts ENGLISH = {
    "Tidy trunk automatically",
    "When you turn this on, when the game starts, and whenever you put a bag into a trunk that already holds one.",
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
    "Loot packed - bags freed: %d",
    "Loot packed - bags freed: %d. Left alone (size unknown): %s",
    "Stopped early, no loot lost",
    "Loot amount changed! Check your bags before saving.",
    "Bags could not be read",
    "Automatic trunk tidying: ON",
    "Automatic trunk tidying: OFF",
    "Error, mod disabled. Details in ViceHook.log",
};

inline constexpr Texts PORTUGUESE = {
    "Organizar porta-malas automaticamente",
    "Ao ligar, ao iniciar o jogo e sempre que você guardar uma bolsa num porta-malas que já tem outra.",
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
    "Saque organizado - bolsas liberadas: %d",
    "Saque organizado - bolsas liberadas: %d. Não movido (tamanho desconhecido): %s",
    "Interrompido antes do fim, nenhum saque perdido",
    "A quantidade de saque mudou! Confira as bolsas antes de salvar.",
    "Não foi possível ler as bolsas",
    "Porta-malas automático: LIGADO",
    "Porta-malas automático: DESLIGADO",
    "Erro, mod desativado. Detalhes em ViceHook.log",
};
