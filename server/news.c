#include <stdio.h>

#include "db.h"
#include "line_io.h"
#include "news.h"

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
