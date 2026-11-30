#ifndef INVENTORY_H
#define INVENTORY_H

#include <raylib.h>
#include <stdint.h>
#include <stdbool.h>

#define MAX_SPELLS 5

typedef struct {
    uint32_t spell_id;
    uint32_t level;
} InventorySlot;

typedef struct {
    uint32_t player_id;
    uint32_t count;
    InventorySlot slots[MAX_SPELLS];
} Inventory;

#endif
