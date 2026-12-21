#ifndef NEWS_H
#define NEWS_H

#define NEWS_INTERVAL_SECONDS (2 * 60)

void send_latest_news(int fd, int category_index);
void send_next_news_to_subscribers(void);

#endif
