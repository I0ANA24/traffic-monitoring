#include "db.h"
#include "news.h"
#include "protocol.h"

static int current_news_position[CATEGORIES_COUNT] = {1, 1, 1};

int newest_news_position(int category_index)
{
  int news_count = db_count_news(categories[category_index]);

  if (news_count == 0)
    return NO_NEWS;

  return current_news_position[category_index] % news_count;
}

int previous_news_position(int category_index)
{
  int news_count = db_count_news(categories[category_index]);

  if (news_count == 0)
    return NO_NEWS;

  return (newest_news_position(category_index) - 1 + news_count) % news_count;
}

void advance_news(void)
{
  int category_index;
  int news_count;

  for (category_index = 0; category_index < CATEGORIES_COUNT; category_index++)
  {
    news_count = db_count_news(categories[category_index]);
    if (news_count == 0)
      continue;

    current_news_position[category_index] = (current_news_position[category_index] + 1) % news_count;
  }
}
