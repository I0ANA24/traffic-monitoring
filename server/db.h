#ifndef DB_H
#define DB_H

#include <stdbool.h>
#include <stddef.h>
#include <time.h>

#include "protocol.h"

#define UNKNOWN_SPEED_LIMIT -1
#define INCIDENT_DURATION_SECONDS (10 * 60)

struct incident
{
  char type[MAX_INCIDENT_TYPE_LENGTH + 1];
  char street[MAX_STREET_NAME_LENGTH + 1];
  int number;
  char user[MAX_USERNAME_LENGTH + 1];
};

bool db_open(void);
bool db_street_exists(const char *street);
int db_get_normal_limit(const char *street);
void db_add_incident(const char *type, const char *street, int number, const char *user);
bool db_has_active_incident(const char *street);
bool db_has_incident_expired_between(const char *street, time_t last_check_time, time_t now);
int db_get_active_incidents(struct incident incidents[], int max_count);
int db_count_news(const char *category);
bool db_get_news_text(const char *category, int news_position, char *text, size_t text_size);

#endif
