#include <string.h>

#include "sessions.h"

struct session sessions[FD_SETSIZE];

void session_reset(int fd)
{
  memset(&sessions[fd], 0, sizeof(sessions[fd]));
  line_buffer_init(&sessions[fd].incoming);
}

bool is_logged_in(int fd)
{
  return sessions[fd].logged_in;
}

bool is_username_already_in_use(const char *user)
{
  int fd;

  for (fd = 0; fd < FD_SETSIZE; fd++)
    if (is_logged_in(fd) && strcmp(sessions[fd].user, user) == 0)
      return true;

  return false;
}
