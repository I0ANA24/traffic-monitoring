#ifndef DB_H
#define DB_H

#include <stdbool.h>

#define UNKNOWN_SPEED_LIMIT -1

bool db_open(void);
bool db_street_exists(const char *street);
int db_get_normal_limit(const char *street);

#endif
