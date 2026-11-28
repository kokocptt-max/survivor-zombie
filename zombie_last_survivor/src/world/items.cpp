#include "world/items.hpp"

namespace zls {

static const ItemDef g_itemDefs[static_cast<int>(ItemId::Count)] = {
    { "Kayu",        false, false },
    { "Batu",        false, false },
    { "Besi",        false, false },
    { "Komponen",    false, false },
    { "Bibit",       false, false },
    { "Makanan Mnt", false, false },
    { "Ransum Masak",false, true  },
    { "Air Bersih",  false, true  },
    { "Perban",      false, true  },
    { "Medkit",      false, true  },
    { "Amunisi",     false, false },
    { "BBM / Bensin",false, false },
    { "Alat Servis", false, true  },
    { "Pemukul Kayu",true,  false },
    { "Pistol 9mm",  true,  false },
    { "Shotgun 12G", true,  false },
    { "Senapan AR",  true,  false }
};

static const CraftingRecipe g_recipes[NUM_CRAFT_RECIPES] = {
    { "Ransum Masak (+1)", ItemId::CookedFood, 1, ItemId::RawFood, 1, ItemId::Wood, 1 },
    { "Perban Darurat (+1)",ItemId::Bandage,   1, ItemId::Wood,    1, ItemId::Seeds, 1 },
    { "Medkit Lengkap (+1)",ItemId::Medkit,    1, ItemId::Bandage, 2, ItemId::Components, 1 },
    { "Paket Amunisi (+12)",ItemId::Ammo,     12, ItemId::Metal,   2, ItemId::Components, 1 },
    { "Alat Servis (+1)",  ItemId::RepairKit,  1, ItemId::Metal,   3, ItemId::Components, 1 },
    { "Senapan AR (+1)",   ItemId::Rifle,      1, ItemId::Metal,   6, ItemId::Components, 4 }
};

const ItemDef& getItemDef(ItemId id) {
    int idx = static_cast<int>(id);
    if (idx < 0 || idx >= static_cast<int>(ItemId::Count)) idx = 0;
    return g_itemDefs[idx];
}

const CraftingRecipe& getCraftRecipe(int index) {
    if (index < 0 || index >= NUM_CRAFT_RECIPES) index = 0;
    return g_recipes[index];
}

ItemId equipSlotToItem(EquipSlot slot) {
    switch (slot) {
        case EquipSlot::Bat:        return ItemId::Bat;
        case EquipSlot::Pistol:     return ItemId::Pistol;
        case EquipSlot::Shotgun:    return ItemId::Shotgun;
        case EquipSlot::Rifle:      return ItemId::Rifle;
        case EquipSlot::CookedFood: return ItemId::CookedFood;
        case EquipSlot::Water:      return ItemId::Water;
        case EquipSlot::Bandage:    return ItemId::Bandage;
        case EquipSlot::Medkit:     return ItemId::Medkit;
        case EquipSlot::RepairKit:  return ItemId::RepairKit;
        default:                    return ItemId::Bat;
    }
}

void Inventory::clear() {
    for (int i = 0; i < static_cast<int>(ItemId::Count); ++i) {
        counts[i] = 0;
    }
}

int Inventory::totalItems() const {
    int sum = 0;
    for (int i = 0; i < static_cast<int>(ItemId::Count); ++i) {
        sum += counts[i];
    }
    return sum;
}

int Inventory::get(ItemId id) const {
    return counts[static_cast<int>(id)];
}

bool Inventory::add(ItemId id, int amount) {
    if (amount <= 0) return true;
    int freeSpace = capacity - totalItems();
    if (freeSpace <= 0) return false;
    int toAdd = (amount > freeSpace) ? freeSpace : amount;
    counts[static_cast<int>(id)] += toAdd;
    return true;
}

bool Inventory::consume(ItemId id, int amount) {
    int idx = static_cast<int>(id);
    if (counts[idx] < amount) return false;
    counts[idx] -= amount;
    return true;
}

bool Inventory::canCraft(int recipeIdx) const {
    if (recipeIdx < 0 || recipeIdx >= NUM_CRAFT_RECIPES) return false;
    const CraftingRecipe& r = g_recipes[recipeIdx];
    return get(r.req1) >= r.req1Count && get(r.req2) >= r.req2Count;
}

bool Inventory::craft(int recipeIdx) {
    if (!canCraft(recipeIdx)) return false;
    const CraftingRecipe& r = g_recipes[recipeIdx];
    consume(r.req1, r.req1Count);
    consume(r.req2, r.req2Count);
    add(r.outputItem, r.outputCount);
    return true;
}

} // namespace zls
