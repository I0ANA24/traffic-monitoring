#include <stdio.h>
#include <string.h>

#include "db.h"
#include "line_io.h"
#include "sessions.h"
#include "speed_limit.h"

#define INCIDENT_SPEED_LIMIT 30

struct speed_limit
{
  int kmh;
  const char *reason;
};

static struct speed_limit compute_limit(const char *street)
{
  struct speed_limit limit;

  if (db_has_active_incident(street))
  {
    limit.kmh = INCIDENT_SPEED_LIMIT;
    limit.reason = "incident";
    return limit;
  }

  limit.kmh = db_get_normal_limit(street);
  limit.reason = "normal";
  return limit;
}

void send_limit(int fd)
{
  char message[LINE_BUFFER_SIZE];
  const char *street = sessions[fd].street;
  struct speed_limit limit = compute_limit(street);

  snprintf(message, sizeof(message), "LIMIT %s %d %s", street, limit.kmh, limit.reason);
  send_line(fd, message);
}

void send_limit_to_street(const char *street)
{
  int fd;
  for (fd = 0; fd < FD_SETSIZE; fd++)
  {
    if (is_logged_in(fd) && strcmp(sessions[fd].street, street) == 0)
      send_limit(fd);
  }
}

int get_limit_kmh(const char *street)
{
  return compute_limit(street).kmh;
}
