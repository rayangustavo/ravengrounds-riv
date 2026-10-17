#include "gameplay/rg_armor.h"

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
