#ifndef PAPER_TEXTURE_H
#define PAPER_TEXTURE_H

#include <memory>
#include "Texture.h"

// Requires a current GL context; preserves binding and unpack alignment.
std::unique_ptr<Texture> createPaperTexture(
    int size = 256,
    unsigned int seed = 580
);

std::unique_ptr<Texture> createInkWashTexture(int size, unsigned int seed);

#endif
