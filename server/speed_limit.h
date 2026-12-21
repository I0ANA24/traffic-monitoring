#ifndef SPEED_LIMIT_H
#define SPEED_LIMIT_H

struct speed_limit
{
  int kmh;
  const char *reason;
};

struct speed_limit compute_limit(const char *street);
int get_limit_kmh(const char *street);

#endif
