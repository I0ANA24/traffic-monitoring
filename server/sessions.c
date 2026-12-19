#include <string.h>

#include "sessions.h"

struct session sessions[FD_SETSIZE];

void session_reset(int fd)
{
  memset(&sessions[fd], 0, sizeof(sessions[fd]));
  line_buffer_init(&sessions[fd].incoming);
}

bool is_user_connected(const char *user)
{
  int fd;

  for (fd = 0; fd < FD_SETSIZE; fd++)
    if (sessions[fd].logged_in && strcmp(sessions[fd].user, user) == 0)
      return true;

  return false;
}
