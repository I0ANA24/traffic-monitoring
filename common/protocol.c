#include <string.h>

#include "protocol.h"

const char *categories[CATEGORIES_COUNT] = {"weather", "sports", "fuel"};
const char *incident_types[INCIDENT_TYPES_COUNT] = {"accident", "jam", "roadwork", "police", "obstacle"};

static int index_in_list(const char *word, const char *list[], int list_size)
{
  int i;

  for (i = 0; i < list_size; i++)
    if (strcmp(word, list[i]) == 0)
      return i;

  return NOT_IN_LIST;
}

int find_category_index(const char *category)
{
  return index_in_list(category, categories, CATEGORIES_COUNT);
}

bool is_category(const char *category)
{
  return find_category_index(category) != NOT_IN_LIST;
}

bool is_incident_type(const char *type)
{
  return index_in_list(type, incident_types, INCIDENT_TYPES_COUNT) != NOT_IN_LIST;
}
