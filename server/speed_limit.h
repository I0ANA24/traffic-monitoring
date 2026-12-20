#ifndef SPEED_LIMIT_H
#define SPEED_LIMIT_H

#include <stdbool.h>

void send_limit(int fd);
int get_limit_kmh(const char *street);
bool send_limit_to_street_if_changed(const char *street, int limit_kmh_before);

#endif
