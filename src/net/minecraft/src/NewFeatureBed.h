#pragma once

#include "BlockBed.h"

// A 1.2.5 bed with a colour-specific 3x2 tile area in the bed atlas.
class NewFeatureBed : public BlockBed
{
public:
    NewFeatureBed(int_t id, int_t bedTileBase, int_t bedItemId, const char *name);

    const char *getTextureFile() const override { return "/newfeatures_beds.png"; }
    int_t getBlockTextureFromSideAndMetadata(int_t side, int_t metadata) override;
    int_t idDropped(int_t metadata, Random &random) override;

private:
    int_t itemId;
};
