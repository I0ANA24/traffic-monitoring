#ifndef DB_H
#define DB_H

#include <stdbool.h>

bool db_open(void);
bool db_street_exists(const char *street);

#endif
