#ifndef CONTEXT_H
#define CONTEXT_H

#include "asset_manager.h"

typedef struct {
    AssetManager assets;
} Context;

Context *context(void);

#endif // CONTEXT_H
