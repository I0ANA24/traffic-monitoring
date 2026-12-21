#include <stdio.h>

#include "line_io.h"
#include "messages.h"
#include "sessions.h"

// OK <command>
void send_ok(int fd, const char *command)
{
  char reply[LINE_BUFFER_SIZE];

  snprintf(reply, sizeof(reply), "OK %s", command);
  send_line(fd, reply);
}

// ERROR <code> <text>
void send_error(int fd, const char *code, const char *text)
{
  char reply[LINE_BUFFER_SIZE];

  snprintf(reply, sizeof(reply), "ERROR %s %s", code, text);
  send_line(fd, reply);
}

void send_to_all_logged_in(const char *line)
{
  int fd;

  for (fd = 0; fd < FD_SETSIZE; fd++)
    if (is_logged_in(fd))
      send_line(fd, line);
}

void send_incident_to_all(const char *type, const char *street, int number, const char *user)
{
  char message[LINE_BUFFER_SIZE];

  snprintf(message, sizeof(message), "INCIDENT %s %s %d %s", type, street, number, user);
  send_to_all_logged_in(message);
}
