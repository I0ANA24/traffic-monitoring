#include <stdio.h>

#include "db.h"
#include "line_io.h"
#include "news.h"
#include "sessions.h"

#define MAX_NEWS_TEXT_LENGTH 200

const char *categories[CATEGORIES_COUNT] = {"weather", "sports", "fuel"};

static int current_news_position[CATEGORIES_COUNT] = {1, 1, 1};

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
  int news_count = db_count_news(categories[category_index]);
  int newest_position;
  int previous_position;

  if (news_count == 0)
    return;

  newest_position = current_news_position[category_index] % news_count;
  previous_position = (newest_position - 1 + news_count) % news_count;

  if (previous_position != newest_position)
    send_news(fd, category_index, previous_position);
  send_news(fd, category_index, newest_position);
}

void send_next_news_to_subscribers(void)
{
  int category_index;
  int news_count;
  int fd;

  for (category_index = 0; category_index < CATEGORIES_COUNT; category_index++)
  {
    news_count = db_count_news(categories[category_index]);
    if (news_count == 0)
      continue;

    current_news_position[category_index] = (current_news_position[category_index] + 1) % news_count;

    for (fd = 0; fd < FD_SETSIZE; fd++)
      if (is_subscribed(fd, category_index))
        send_news(fd, category_index, current_news_position[category_index]);
  }
}
