#include <stdio.h>

#include "db.h"
#include "line_io.h"
#include "sessions.h"
#include "speed_limit.h"

#define INCIDENT_SPEED_LIMIT 30
#define JAM_SPEED_LIMIT 20
#define JAM_MIN_DRIVERS 2
#define JAM_MAX_AVERAGE_SPEED 10

struct speed_limit
{
  int kmh;
  const char *reason;
};

static bool is_traffic_jam(const char *street)
{
  int fd;
  int drivers_count = 0;
  int speed_sum = 0;

  for (fd = 0; fd < FD_SETSIZE; fd++)
    if (is_driver_on_street(fd, street) && sessions[fd].speed != UNKNOWN_SPEED)
    {
      drivers_count++;
      speed_sum += sessions[fd].speed;
    }

  return drivers_count >= JAM_MIN_DRIVERS && speed_sum / drivers_count < JAM_MAX_AVERAGE_SPEED;
}

static struct speed_limit compute_limit(const char *street)
{
  struct speed_limit limit;

  if (db_has_active_incident(street))
  {
    limit.kmh = INCIDENT_SPEED_LIMIT;
    limit.reason = "incident";
    return limit;
  }

  if (is_traffic_jam(street))
  {
    limit.kmh = JAM_SPEED_LIMIT;
    limit.reason = "jam";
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

static void send_limit_to_street(const char *street)
{
  int fd;

  for (fd = 0; fd < FD_SETSIZE; fd++)
    if (is_driver_on_street(fd, street))
      send_limit(fd);
}

int get_limit_kmh(const char *street)
{
  return compute_limit(street).kmh;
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
