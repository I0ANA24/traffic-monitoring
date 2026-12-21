#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdbool.h>

#define SERVER_PORT 2728
#define MAX_LINE_LENGTH 256  // without '\n'
#define MAX_USERNAME_LENGTH 32
#define MAX_STREET_NAME_LENGTH 100
#define MAX_INCIDENT_TYPE_LENGTH 16
#define MAX_SPEED 250
#define SPEED_UPDATE_INTERVAL_SECONDS 60
#define CATEGORIES_COUNT 3
#define INCIDENT_TYPES_COUNT 5
#define NOT_IN_LIST -1

extern const char *categories[CATEGORIES_COUNT];
extern const char *incident_types[INCIDENT_TYPES_COUNT];

int find_category_index(const char *category);
bool is_category(const char *category);
bool is_incident_type(const char *type);

#endif
