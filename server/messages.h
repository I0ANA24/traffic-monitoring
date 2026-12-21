#ifndef MESSAGES_H
#define MESSAGES_H

void send_ok(int fd, const char *command);
void send_error(int fd, const char *code, const char *text);
void send_to_all_logged_in(const char *line);
void send_incident_to_all(const char *type, const char *street, int number, const char *user);

#endif
