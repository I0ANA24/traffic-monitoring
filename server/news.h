#ifndef NEWS_H
#define NEWS_H

#include "protocol.h"

#define NEWS_INTERVAL_SECONDS (2 * 60)

extern const char *categories[CATEGORIES_COUNT];

void send_latest_news(int fd, int category_index);
void send_next_news_to_subscribers(void);

#endif
