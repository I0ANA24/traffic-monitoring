#ifndef MESSAGES_H
#define MESSAGES_H

#include <stdbool.h>
#include <time.h>

void send_ok(int fd, const char *command);
void send_error(int fd, const char *code, const char *text);
void send_to_all_logged_in(const char *line);
void send_incident_to_all(const char *type, const char *street, int number, const char *user);
void send_active_incidents(int fd);
void send_limit(int fd);
bool send_limit_to_street_if_changed(const char *street, int limit_kmh_before);
void send_limit_if_incidents_expired(time_t last_check_time, time_t now);
void send_latest_news(int fd, int category_index);
void send_newest_news_to_subscribers(void);

#endif
