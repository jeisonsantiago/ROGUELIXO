#ifndef CONTEXT_H
#define CONTEXT_H

#include "asset_manager.h"
#include "game_state.h"

typedef struct {
    AssetManager assets;
    GameState game_state;
} Context;

Context *context(void);

#endif // CONTEXT_H
