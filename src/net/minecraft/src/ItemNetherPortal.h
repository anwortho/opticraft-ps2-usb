#pragma once

#include "ItemBlock.h"

// The Nether portal is a technical, frame-validated block. This item is only
// exposed by the Creative inventory and places the block with a private
// metadata flag so a standalone decorative portal does not delete itself.
class ItemNetherPortal : public ItemBlock
{
public:
    explicit ItemNetherPortal(int id) : ItemBlock(id) {}

    int getMetadata(int damage) override
    {
        (void)damage;
        return 8;
    }
};
