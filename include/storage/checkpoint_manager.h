#pragma once
#include "storage/database.h"

// Synchronous checkpoint. Requires an open, idle database with no pins.
int checkpoint_execute(Database *db);
