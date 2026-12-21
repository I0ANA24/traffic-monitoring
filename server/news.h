#ifndef NEWS_H
#define NEWS_H

#define NEWS_INTERVAL_SECONDS (2 * 60)
#define NO_NEWS -1

int newest_news_position(int category_index);
int previous_news_position(int category_index);
void advance_news(void);

#endif
