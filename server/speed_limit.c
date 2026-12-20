#include <stdio.h>

#include "db.h"
#include "line_io.h"
#include "sessions.h"
#include "speed_limit.h"

struct speed_limit
{
  int kmh;
  const char *reason;
};

static struct speed_limit compute_limit(const char *street)
{
  struct speed_limit limit;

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
