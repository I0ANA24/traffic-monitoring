#include <string.h>
#include <stdio.h>

#include "sessions.h"

struct session sessions[FD_SETSIZE];

void session_reset(int fd)
{
  memset(&sessions[fd], 0, sizeof(sessions[fd]));
  line_buffer_init(&sessions[fd].incoming);
  sessions[fd].speed = UNKNOWN_SPEED;
}

bool is_logged_in(int fd)
{
  return sessions[fd].logged_in;
}

bool is_driver_on_street(int fd, const char *street)
{
  return is_logged_in(fd) && strcmp(sessions[fd].street, street) == 0;
}

bool is_subscribed(int fd, int category_index)
{
  return is_logged_in(fd) && sessions[fd].subscribed[category_index];
}

bool is_username_already_in_use(const char *user)
{
  int fd;

  for (fd = 0; fd < FD_SETSIZE; fd++)
    if (is_logged_in(fd) && strcmp(sessions[fd].user, user) == 0)
      return true;

  return false;
}

bool has_old_speed(int fd, time_t now)
{
  return is_logged_in(fd) && sessions[fd].speed != UNKNOWN_SPEED &&
         now - sessions[fd].last_speed_time >= SPEED_EXPIRY_SECONDS;
}

void session_set_location(int fd, const char *street, int number)
{
  snprintf(sessions[fd].street, sizeof(sessions[fd].street), "%s", street);
  sessions[fd].number = number;
}

void session_set_speed(int fd, int speed)
{
  sessions[fd].speed = speed;
  sessions[fd].last_speed_time = time(NULL);
}

void session_forget_speed(int fd)
{
  sessions[fd].speed = UNKNOWN_SPEED;
}

void session_set_subscribed(int fd, int category_index, bool subscribed)
{
  sessions[fd].subscribed[category_index] = subscribed;
}
