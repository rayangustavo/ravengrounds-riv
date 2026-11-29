#include "core/rg_race.h"

#include <string.h>

static const rg_race_def_t s_races[RG_RACE_COUNT] = {
    {
        .id = "halfling",
        .display_name = "Halfling",
        .title = "O Gatuno das Sombras",
        .tagline = "Passos silenciosos e astúcia voraz sob grilhões de ferro.",
        .lore =
            "Pequenos demais para serem notados pelos carrascos até que seja tarde demais. Nas "
            "catacumbas esquecidas de Ravengrounds, os Halflings sobreviveram alimentando-se de "
            "musgo podre e esquivando-se das abominações que rondam os corredores. Suas mãos "
            "calejadas conhecem cada fenda na pedra, e seu instinto de sobrevivência é afiado "
            "como uma adaga enferrujada.",
        .traits_summary = "-10 HP, +2 Spd, +5% Crit. Passiva: +15 Escudo no Turno 1.",
        .portrait_index = 0,
    },
    {
        .id = "dwarf",
        .display_name = "Anão",
        .title = "O Quebrador de Rochas",
        .tagline = "Ossos de granito e teimosia ancestral forjada nas profundezas.",
        .lore = "Vindos das minas sepultadas pelo colapso dos antigos reinos, os Anões carregam o "
                "peso da montanha em seus ombros largos. Mesmo acorrentados com ferro negro, sua "
                "determinação permanece inabalável. Dizem que o sangue de um anão é tão denso "
                "quanto o óleo das forjas, capaz de resistir ao veneno e suportar castigos que "
                "dobrariam qualquer outra criatura.",
        .traits_summary = "+20 HP, +3 Arm, -1 Spd. Passiva: -25% dano de Burn/Poison/Bleed.",
        .portrait_index = 1,
    },
    {
        .id = "human",
        .display_name = "Humano",
        .title = "A Chama Indomável",
        .tagline = "Vontade férrea e adaptabilidade implacável perante o abismo.",
        .lore = "Filhos de uma terra devastada por rituais profanos, os Humanos de Ravengrounds "
                "aprenderam a não temer a escuridão, mas a devorá-la. Sem a longevidade dos elfos "
                "ou a carcaça de pedra dos anões, eles sobrevivem através de uma obstinação "
                "implacável. Mesmo banhados em sangue e manietados, seus olhos brilham com a fome "
                "de desforra e liberdade.",
        .traits_summary = "+1 Fis/Mag/Arm/Res. Passiva: +2 SP inicial e +1 SP por vitória.",
        .portrait_index = 2,
    },
    {
        .id = "elf",
        .display_name = "Elfo",
        .title = "O Exilado do Crepúsculo",
        .tagline = "Olhar penetrante moldado por séculos de sussurros arcanos.",
        .lore = "Descendentes de linhagens outrora nobres que contemplaram os mistérios proibidos "
                "do cosmos além das estrelas mortas. Sua ligação com as correntes de éter torna-os "
                "sensíveis às corrupções do abismo. Prisioneiro em grilhões gravados com runas "
                "supressoras, o elfo suporta o suplício em um transe etéreo, aguardando o momento "
                "em que a trama do vazio romperá os ferrolhos.",
        .traits_summary = "+20 MP, +2 Mag, +1 Spd. Passiva: recupera 3 MP ao conjurar skill.",
        .portrait_index = 3,
    },
    {
        .id = "orc",
        .display_name = "Orc",
        .title = "O Colosso Acorrentado",
        .tagline = "Fúria indomável que ferve em veias marcadas por cicatrizes ancestrais.",
        .lore = "Nascidos nos ermos acidentados e temperados na violência crua dos clãs do norte, "
                "os Orcs foram aprisionados por legiões de cultistas temerosos de sua força "
                "colossal. As correntes que o prendem estão marcadas pela tensão de seus músculos "
                "brutais. A dor não o enfraquece; ela apenas acende a fornalha de sua fúria "
                "marcial.",
        .traits_summary = "+10 HP, -10 MP, +3 Fis. Passiva: +20% dano com HP < 50%.",
        .portrait_index = 4,
    },
};

int rg_race_count(void) { return RG_RACE_COUNT; }

const rg_race_def_t *rg_race_get_all(void) { return s_races; }

const rg_race_def_t *rg_race_get_by_id(const char *id) {
    if (!id) {
        return &s_races[2]; // Default Human
    }
    for (int i = 0; i < RG_RACE_COUNT; i++) {
        if (strcmp(s_races[i].id, id) == 0) {
            return &s_races[i];
        }
    }
    return &s_races[2]; // Default Human
}

const rg_race_def_t *rg_race_get_by_index(int idx) {
    if (idx < 0) {
        idx = 0;
    }
    if (idx >= RG_RACE_COUNT) {
        idx = RG_RACE_COUNT - 1;
    }
    return &s_races[idx];
}

int rg_race_get_index(const char *id) {
    if (!id) {
        return 2; // Default Human index
    }
    for (int i = 0; i < RG_RACE_COUNT; i++) {
        if (strcmp(s_races[i].id, id) == 0) {
            return i;
        }
    }
    return 2; // Default Human index
}