#pragma once

#include <cstdint>

namespace zls {

enum class ItemId : uint8_t {
    Wood = 0,
    Stone,
    Metal,
    Components,
    Seeds,
    RawFood,
    CookedFood,
    Water,
    Bandage,
    Medkit,
    Ammo,
    Fuel,
    RepairKit,
    Bat,
    Pistol,
    Shotgun,
    Rifle,
    Count
};

enum class EquipSlot : uint8_t {
    Bat = 0,
    Pistol,
    Shotgun,
    Rifle,
    CookedFood,
    Water,
    Bandage,
    Medkit,
    RepairKit,
    Count
};

struct ItemDef {
    const char* name;
    bool isWeapon;
    bool isConsumable;
};

struct CraftingRecipe {
    const char* name;
    ItemId outputItem;
    int outputCount;
    ItemId req1;
    int req1Count;
    ItemId req2;
    int req2Count;
};

constexpr int NUM_CRAFT_RECIPES = 6;

const ItemDef& getItemDef(ItemId id);
const CraftingRecipe& getCraftRecipe(int index);
ItemId equipSlotToItem(EquipSlot slot);

struct Inventory {
    int counts[static_cast<int>(ItemId::Count)]{};
    int capacity = 240;

    void clear();
    int totalItems() const;
    int get(ItemId id) const;
    bool add(ItemId id, int amount);
    bool consume(ItemId id, int amount);
    bool canCraft(int recipeIdx) const;
    bool craft(int recipeIdx);
};

} // namespace zls
