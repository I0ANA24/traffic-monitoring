#include "db.h"
#include "sessions.h"
#include "speed_limit.h"

#define INCIDENT_SPEED_LIMIT 30
#define JAM_SPEED_LIMIT 20
#define JAM_MIN_DRIVERS 2
#define JAM_MAX_AVERAGE_SPEED 10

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

struct speed_limit compute_limit(const char *street)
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

int get_limit_kmh(const char *street)
{
  return compute_limit(street).kmh;
}
