#ifndef SPEED_LIMIT_H
#define SPEED_LIMIT_H

void send_limit(int fd);
void send_limit_to_street(const char *street);
int get_limit_kmh(const char *street);

#endif
