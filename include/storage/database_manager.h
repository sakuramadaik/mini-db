#pragma once
#include "storage/catalog_manager.h"

int database_open(Database *db, const char *path);
int database_sync(Database *db);
int database_close(Database *db);
int database_create_table(Database *db, const char *name, const Schema *schema, Table *out);
int database_open_table(Database *db, const char *name, Table *out);
