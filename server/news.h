#ifndef NEWS_H
#define NEWS_H

#include "protocol.h"

extern const char *categories[CATEGORIES_COUNT];

void send_latest_news(int fd, int category_index);

#endif
