#include "context.h"

static Context instance;
Context *context(void) { return &instance; }