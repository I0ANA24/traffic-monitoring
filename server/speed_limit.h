#ifndef SPEED_LIMIT_H
#define SPEED_LIMIT_H

#include <stdbool.h>
#include <time.h>

void send_limit(int fd);
int get_limit_kmh(const char *street);
bool send_limit_to_street_if_changed(const char *street, int limit_kmh_before);
void send_limit_if_incidents_expired(time_t last_check_time, time_t now);

#endif
