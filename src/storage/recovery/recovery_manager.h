#pragma once
#include "storage/database.h"

// Called only during open, after matching the database and WAL identities.
int recovery_run(Database *db);
