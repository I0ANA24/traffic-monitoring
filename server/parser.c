#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "db.h"
#include "line_io.h"
#include "messages.h"
#include "parser.h"
#include "protocol.h"
#include "sessions.h"

// splits the line into words separated by spaces and returns how many words there are
// only the first MAX_WORDS are saved in words, but all of them are counted
int split_words(char *line, char *words[])
{
  int count = 0;
  char *word = strtok(line, " ");

  while (word != NULL)
  {
    if (count < MAX_WORDS)
      words[count] = word;
    count++;
    word = strtok(NULL, " ");
  }

  return count;
}

bool check_logged_in(int fd)
{
  if (is_logged_in(fd))
    return true;

  send_error(fd, "NOT_AUTHENTICATED", "you have to log in first");
  return false;
}

// checks that the line has exactly as many words as needed
// if not, sends ERROR FORMAT with the correct form of the command
bool has_word_count(int fd, int word_count, int expected, const char *usage)
{
  char text[LINE_BUFFER_SIZE];

  if (word_count == expected)
    return true;

  snprintf(text, sizeof(text), "usage: %s", usage);
  send_error(fd, "FORMAT", text);
  return false;
}

// true if the text is made only of digits
static bool is_number(const char *text)
{
  int i;

  if (text[0] == '\0')
    return false;

  for (i = 0; text[i] != '\0'; i++)
    if (!isdigit((unsigned char)text[i]))
      return false;

  return true;
}

// the street number: integer >= 1
static bool check_street_number(int fd, const char *text)
{
  if (is_number(text) && atoi(text) >= 1)
    return true;

  send_error(fd, "FORMAT", "the street number must be an integer >= 1");
  return false;
}

static bool check_street(int fd, const char *street)
{
  if (db_street_exists(street))
    return true;

  send_error(fd, "UNKNOWN_STREET", "unknown street");
  return false;
}

bool check_location(int fd, const char *street, const char *number_text)
{
  return check_street(fd, street) && check_street_number(fd, number_text);
}

// the speed: number between 0 and MAX_SPEED
bool check_speed(int fd, const char *text)
{
  int speed;

  if (!is_number(text))
  {
    send_error(fd, "FORMAT", "the speed must be a number");
    return false;
  }

  speed = atoi(text);
  if (speed < 0 || speed > MAX_SPEED)
  {
    send_error(fd, "INVALID_VALUE", "the speed must be between 0 and 250");
    return false;
  }

  return true;
}

bool check_incident_type(int fd, const char *type)
{
  if (is_incident_type(type))
    return true;

  send_error(fd, "INVALID_VALUE", "unknown incident type");
  return false;
}

bool check_category(int fd, const char *category)
{
  if (is_category(category))
    return true;

  send_error(fd, "UNKNOWN_CATEGORY", "the categories are weather, sports, fuel");
  return false;
}
