#include "gameplay/rg_armor.h"

#include <string.h>

const char *rg_armor_slot_name(rg_armor_slot_t slot) {
    switch (slot) {
    case RG_ARMOR_SLOT_HELMET:
        return "Helmet";
    case RG_ARMOR_SLOT_CHEST:
        return "Armor";
    case RG_ARMOR_SLOT_LEGS:
        return "Legs";
    case RG_ARMOR_SLOT_BOOTS:
        return "Boots";
    default:
        return "Weapon";
    }
}

rg_armor_opt_t rg_armor_opt_none(void) {
    rg_armor_opt_t slot;
    memset(&slot, 0, sizeof(slot));
    slot.present = false;
    return slot;
}

rg_armor_opt_t rg_armor_opt_some(const rg_armor_t *item) {
    rg_armor_opt_t slot = rg_armor_opt_none();
    if (item != NULL) {
        slot.present = true;
        slot.item = *item;
    }
    return slot;
}
