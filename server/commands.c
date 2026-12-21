#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "commands.h"
#include "db.h"
#include "line_io.h"
#include "news.h"
#include "sessions.h"
#include "speed_limit.h"

#define MAX_WORDS 5 // REPORT <type> <street> <number> has the most words (4)
#define MAX_SPEED 250
#define INCIDENT_TYPES_COUNT 5
#define NOT_IN_LIST -1

static const char *incident_types[INCIDENT_TYPES_COUNT] = {"accident", "jam", "roadwork", "police", "obstacle"};

static void handle_login(int fd, char *words[], int word_count);
static void handle_speed(int fd, char *words[], int word_count);
static void handle_move(int fd, char *words[], int word_count);
static void handle_report(int fd, char *words[], int word_count);
static void handle_subscribe(int fd, char *words[], int word_count);
static void handle_unsubscribe(int fd, char *words[], int word_count);
static void handle_exit(int fd, int word_count);

static int split_words(char *line, char *words[]);
static bool check_logged_in(int fd);
static bool has_word_count(int fd, int word_count, int expected, const char *usage);
static bool is_number(const char *text);
static int index_in_list(const char *word, const char *list[], int list_size);
static bool is_in_list(const char *word, const char *list[], int list_size);
static int category_index(const char *category);
static bool check_street_number(int fd, const char *text);
static bool check_street(int fd, const char *street);
static bool check_location(int fd, const char *street, const char *number_text);
static bool check_speed(int fd, const char *text);
static bool check_incident_type(int fd, const char *type);
static bool check_category(int fd, const char *category);
static void send_ok(int fd, const char *command);
static void send_incident_to_all(const char *type, const char *street, int number, const char *user);

// recognizes the command by its first word and replies to the client
void process_client_line(int fd, const char *line)
{
  char copy[LINE_BUFFER_SIZE]; // strtok modifies the string, so we work on a copy
  char *words[MAX_WORDS];
  int word_count;

  printf("[server] Client %d sent: %s\n", fd, line);
  fflush(stdout);

  strcpy(copy, line);
  word_count = split_words(copy, words);
  if (word_count == 0) // empty line
    return;

  if (strcmp(words[0], "LOGIN") == 0)
    handle_login(fd, words, word_count);
  else if (strcmp(words[0], "SPEED") == 0)
    handle_speed(fd, words, word_count);
  else if (strcmp(words[0], "MOVE") == 0)
    handle_move(fd, words, word_count);
  else if (strcmp(words[0], "REPORT") == 0)
    handle_report(fd, words, word_count);
  else if (strcmp(words[0], "SUBSCRIBE") == 0)
    handle_subscribe(fd, words, word_count);
  else if (strcmp(words[0], "UNSUBSCRIBE") == 0)
    handle_unsubscribe(fd, words, word_count);
  else if (strcmp(words[0], "EXIT") == 0)
    handle_exit(fd, word_count);
  else
    send_error(fd, "UNKNOWN_COMMAND", "unknown command");
}

static void handle_login(int fd, char *words[], int word_count)
{
  if (!has_word_count(fd, word_count, 4, "LOGIN <user> <street> <number>") ||
      !check_location(fd, words[2], words[3]))
    return;

  if (is_logged_in(fd))
  {
    send_error(fd, "ALREADY_AUTHENTICATED", "you are already logged in");
    return;
  }

  if (strlen(words[1]) > MAX_USERNAME_LENGTH)
  {
    send_error(fd, "INVALID_VALUE", "the name can have at most 32 characters");
    return;
  }

  if (is_username_already_in_use(words[1]))
  {
    send_error(fd, "USERNAME_TAKEN", "this name is already in use");
    return;
  }

  snprintf(sessions[fd].user, sizeof(sessions[fd].user), "%s", words[1]);
  session_set_location(fd, words[2], atoi(words[3]));
  sessions[fd].logged_in = true;

  send_ok(fd, "LOGIN");
  send_limit(fd);
}

static void handle_speed(int fd, char *words[], int word_count)
{
  const char *street;
  int speed;
  int limit_kmh_before;

  if (!check_logged_in(fd) ||
      !has_word_count(fd, word_count, 2, "SPEED <kmh>") ||
      !check_speed(fd, words[1]))
    return;

  street = sessions[fd].street;
  speed = atoi(words[1]);

  limit_kmh_before = get_limit_kmh(street);
  session_set_speed(fd, speed);

  if (!send_limit_to_street_if_changed(street, limit_kmh_before))
    send_limit(fd);
}

static void handle_move(int fd, char *words[], int word_count)
{
  char old_street[MAX_STREET_NAME_LENGTH + 1];
  const char *new_street;
  int new_number;
  int old_street_limit_kmh_before;
  int new_street_limit_kmh_before;

  if (!check_logged_in(fd) ||
      !has_word_count(fd, word_count, 3, "MOVE <street> <number>") ||
      !check_location(fd, words[1], words[2]))
    return;

  snprintf(old_street, sizeof(old_street), "%s", sessions[fd].street);
  new_street = words[1];
  new_number = atoi(words[2]);

  old_street_limit_kmh_before = get_limit_kmh(old_street);
  new_street_limit_kmh_before = get_limit_kmh(new_street);

  session_set_location(fd, new_street, new_number);
  send_ok(fd, "MOVE");

  send_limit_to_street_if_changed(old_street, old_street_limit_kmh_before);
  if (!send_limit_to_street_if_changed(new_street, new_street_limit_kmh_before))
    send_limit(fd);
}

static void handle_report(int fd, char *words[], int word_count)
{
  const char *type;
  const char *street;
  int number;
  int limit_kmh_before;

  if (!check_logged_in(fd) ||
      !has_word_count(fd, word_count, 4, "REPORT <type> <street> <number>") ||
      !check_incident_type(fd, words[1]) ||
      !check_location(fd, words[2], words[3]))
    return;

  type = words[1];
  street = words[2];
  number = atoi(words[3]);

  send_ok(fd, "REPORT");

  limit_kmh_before = get_limit_kmh(street);
  db_add_incident(type, street, number, sessions[fd].user);

  send_incident_to_all(type, street, number, sessions[fd].user);
  send_limit_to_street_if_changed(street, limit_kmh_before);
}

static void handle_subscribe(int fd, char *words[], int word_count)
{
  const char *category;
  int category_position;
  char command[LINE_BUFFER_SIZE];

  if (!check_logged_in(fd) ||
      !has_word_count(fd, word_count, 2, "SUBSCRIBE <category>") ||
      !check_category(fd, words[1]))
    return;

  category = words[1];
  category_position = category_index(category);
  session_set_subscribed(fd, category_position, true);

  snprintf(command, sizeof(command), "SUBSCRIBE %s", category);
  send_ok(fd, command);
  send_latest_news(fd, category_position);
}

static void handle_unsubscribe(int fd, char *words[], int word_count)
{
  const char *category;
  char command[LINE_BUFFER_SIZE];

  if (!check_logged_in(fd) ||
      !has_word_count(fd, word_count, 2, "UNSUBSCRIBE <category>") ||
      !check_category(fd, words[1]))
    return;

  category = words[1];
  session_set_subscribed(fd, category_index(category), false);

  snprintf(command, sizeof(command), "UNSUBSCRIBE %s", category);
  send_ok(fd, command);
}

static void handle_exit(int fd, int word_count)
{
  if (has_word_count(fd, word_count, 1, "EXIT"))
  {
    send_ok(fd, "EXIT");
    sessions[fd].wants_to_leave = true;
  }
}

// splits the line into words separated by spaces and returns how many words there are
// only the first MAX_WORDS are saved in words, but all of them are counted
static int split_words(char *line, char *words[])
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

static bool check_logged_in(int fd)
{
  if (is_logged_in(fd))
    return true;

  send_error(fd, "NOT_AUTHENTICATED", "you have to log in first");
  return false;
}

// checks that the line has exactly as many words as needed
// if not, sends ERROR FORMAT with the correct form of the command
static bool has_word_count(int fd, int word_count, int expected, const char *usage)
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

static int index_in_list(const char *word, const char *list[], int list_size)
{
  int i;

  for (i = 0; i < list_size; i++)
    if (strcmp(word, list[i]) == 0)
      return i;

  return NOT_IN_LIST;
}

static bool is_in_list(const char *word, const char *list[], int list_size)
{
  return index_in_list(word, list, list_size) != NOT_IN_LIST;
}

static int category_index(const char *category)
{
  return index_in_list(category, categories, CATEGORIES_COUNT);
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

static bool check_location(int fd, const char *street, const char *number_text)
{
  return check_street(fd, street) && check_street_number(fd, number_text);
}

// the speed: number between 0 and MAX_SPEED
static bool check_speed(int fd, const char *text)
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

static bool check_incident_type(int fd, const char *type)
{
  if (is_in_list(type, incident_types, INCIDENT_TYPES_COUNT))
    return true;

  send_error(fd, "INVALID_VALUE", "unknown incident type");
  return false;
}

static bool check_category(int fd, const char *category)
{
  if (is_in_list(category, categories, CATEGORIES_COUNT))
    return true;

  send_error(fd, "UNKNOWN_CATEGORY", "the categories are weather, sports, fuel");
  return false;
}

// OK <command>
static void send_ok(int fd, const char *command)
{
  char reply[LINE_BUFFER_SIZE];

  snprintf(reply, sizeof(reply), "OK %s", command);
  send_line(fd, reply);
}

static void send_incident_to_all(const char *type, const char *street, int number, const char *user)
{
  char message[LINE_BUFFER_SIZE];

  snprintf(message, sizeof(message), "INCIDENT %s %s %d %s", type, street, number, user);
  send_to_all_logged_in(message);
}

// ERROR <code> <text>
void send_error(int fd, const char *code, const char *text)
{
  char reply[LINE_BUFFER_SIZE];

  snprintf(reply, sizeof(reply), "ERROR %s %s", code, text);
  send_line(fd, reply);
}
