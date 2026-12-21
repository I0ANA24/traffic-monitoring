#include <stdio.h>

#include "db.h"
#include "line_io.h"
#include "messages.h"
#include "sessions.h"
#include "speed_limit.h"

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

void send_limit(int fd)
{
  char message[LINE_BUFFER_SIZE];
  const char *street = sessions[fd].street;
  struct speed_limit limit = compute_limit(street);

  snprintf(message, sizeof(message), "LIMIT %s %d %s", street, limit.kmh, limit.reason);
  send_line(fd, message);
}

static void send_limit_to_street(const char *street)
{
  int fd;

  for (fd = 0; fd < FD_SETSIZE; fd++)
    if (is_driver_on_street(fd, street))
      send_limit(fd);
}

bool send_limit_to_street_if_changed(const char *street, int limit_kmh_before)
{
  if (get_limit_kmh(street) == limit_kmh_before)
    return false;

  send_limit_to_street(street);
  return true;
}

void send_limit_if_incidents_expired(time_t last_check_time, time_t now)
{
  int fd;

  for (fd = 0; fd < FD_SETSIZE; fd++)
    if (is_logged_in(fd) && db_has_incident_expired_between(sessions[fd].street, last_check_time, now))
      send_limit(fd);
}
