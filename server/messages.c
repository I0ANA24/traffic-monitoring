#include <stdio.h>

#include "db.h"
#include "line_io.h"
#include "messages.h"
#include "news.h"
#include "protocol.h"
#include "sessions.h"
#include "speed_limit.h"

#define MAX_NEWS_TEXT_LENGTH 200
#define MAX_INCIDENTS_AT_LOGIN 20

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

static void format_incident(char *message, size_t message_size,
                            const char *type, const char *street, int number, const char *user)
{
  snprintf(message, message_size, "INCIDENT %s %s %d %s", type, street, number, user);
}

void send_incident_to_all(const char *type, const char *street, int number, const char *user)
{
  char message[LINE_BUFFER_SIZE];

  format_incident(message, sizeof(message), type, street, number, user);
  send_to_all_logged_in(message);
}

void send_active_incidents(int fd)
{
  struct incident incidents[MAX_INCIDENTS_AT_LOGIN];
  char message[LINE_BUFFER_SIZE];
  int incidents_count;
  int i;

  incidents_count = db_get_active_incidents(incidents, MAX_INCIDENTS_AT_LOGIN);

  for (i = 0; i < incidents_count; i++)
  {
    format_incident(message, sizeof(message), incidents[i].type, incidents[i].street,
                    incidents[i].number, incidents[i].user);
    send_line(fd, message);
  }
}

static void send_warning_if_speeding(int fd, int limit_kmh)
{
  char message[LINE_BUFFER_SIZE];
  int speed = sessions[fd].speed;

  if (speed == UNKNOWN_SPEED || speed <= limit_kmh)
    return;

  snprintf(message, sizeof(message), "WARNING SPEEDING %d %d", speed, limit_kmh);
  send_line(fd, message);
}

void send_limit(int fd)
{
  char message[LINE_BUFFER_SIZE];
  const char *street = sessions[fd].street;
  struct speed_limit limit = compute_limit(street);

  snprintf(message, sizeof(message), "LIMIT %s %d %s", street, limit.kmh, limit.reason);
  send_line(fd, message);

  send_warning_if_speeding(fd, limit.kmh);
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

static void send_news(int fd, int category_index, int news_position)
{
  char news_text[MAX_NEWS_TEXT_LENGTH + 1];
  char message[LINE_BUFFER_SIZE];

  if (!db_get_news_text(categories[category_index], news_position, news_text, sizeof(news_text)))
    return;

  snprintf(message, sizeof(message), "NEWS %s %s", categories[category_index], news_text);
  send_line(fd, message);
}

void send_latest_news(int fd, int category_index)
{
  int newest_position = newest_news_position(category_index);
  int previous_position = previous_news_position(category_index);

  if (newest_position == NO_NEWS)
    return;

  if (previous_position != newest_position)
    send_news(fd, category_index, previous_position);
  send_news(fd, category_index, newest_position);
}

void send_newest_news_to_subscribers(void)
{
  int category_index;
  int newest_position;
  int fd;

  for (category_index = 0; category_index < CATEGORIES_COUNT; category_index++)
  {
    newest_position = newest_news_position(category_index);
    if (newest_position == NO_NEWS)
      continue;

    for (fd = 0; fd < FD_SETSIZE; fd++)
      if (is_subscribed(fd, category_index))
        send_news(fd, category_index, newest_position);
  }
}
