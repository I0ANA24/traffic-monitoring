#ifndef DB_H
#define DB_H

#include <stdbool.h>

#define UNKNOWN_SPEED_LIMIT -1
#define INCIDENT_DURATION_SECONDS (10 * 60)

bool db_open(void);
bool db_street_exists(const char *street);
int db_get_normal_limit(const char *street);
void db_add_incident(const char *type, const char *street, int number, const char *user);
bool db_has_active_incident(const char *street);

#endif
