#include <string.h>

#include "sessions.h"

struct session sessions[FD_SETSIZE];

void session_reset(int fd)
{
  memset(&sessions[fd], 0, sizeof(sessions[fd]));
  line_buffer_init(&sessions[fd].incoming);
}
