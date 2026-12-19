#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "commands.h"
#include "line_io.h"
#include "sessions.h"

#define MAX_WORDS 5 // RAPORT <tip> <strada> <numar> are cele mai multe cuvinte (4)
#define MAX_SPEED 250
#define INCIDENT_TYPES_COUNT 5
#define CATEGORIES_COUNT 3

static const char *incident_types[INCIDENT_TYPES_COUNT] = {"accident", "blocaj", "lucrari", "politie", "obstacol"};
static const char *categories[CATEGORIES_COUNT] = {"vreme", "sport", "peco"};

static void handle_login(int fd, char *words[], int word_count);
static void handle_viteza(int fd, char *words[], int word_count);
static void handle_muta(int fd, char *words[], int word_count);
static void handle_raport(int fd, char *words[], int word_count);
static void handle_abonare(int fd, char *words[], int word_count);
static void handle_dezabonare(int fd, char *words[], int word_count);
static void handle_iesire(int fd, int word_count);

static int split_words(char *line, char *words[]);
static bool check_logged_in(int fd);
static bool has_word_count(int fd, int word_count, int expected, const char *usage);
static bool is_number(const char *text);
static bool is_in_list(const char *word, const char *list[], int list_size);
static bool check_street_number(int fd, const char *text);
static bool check_speed(int fd, const char *text);
static bool check_incident_type(int fd, const char *type);
static bool check_category(int fd, const char *category);
static void send_ok(int fd, const char *command);

// recunoaste comanda dupa primul cuvant si raspunde clientului
void process_client_line(int fd, const char *line)
{
  char copy[LINE_BUFFER_SIZE]; // strtok modifica sirul, asa ca lucram pe o copie
  char *words[MAX_WORDS];
  int word_count;

  printf("[server] Clientul %d a trimis: %s\n", fd, line);
  fflush(stdout);

  strcpy(copy, line);
  word_count = split_words(copy, words);
  if (word_count == 0) // linie goala
    return;

  if (strcmp(words[0], "LOGIN") == 0)
    handle_login(fd, words, word_count);
  else if (strcmp(words[0], "VITEZA") == 0)
    handle_viteza(fd, words, word_count);
  else if (strcmp(words[0], "MUTA") == 0)
    handle_muta(fd, words, word_count);
  else if (strcmp(words[0], "RAPORT") == 0)
    handle_raport(fd, words, word_count);
  else if (strcmp(words[0], "ABONARE") == 0)
    handle_abonare(fd, words, word_count);
  else if (strcmp(words[0], "DEZABONARE") == 0)
    handle_dezabonare(fd, words, word_count);
  else if (strcmp(words[0], "IESIRE") == 0)
    handle_iesire(fd, word_count);
  else
    send_error(fd, "COMANDA_NECUNOSCUTA", "comanda necunoscuta");
}

static void handle_login(int fd, char *words[], int word_count)
{
  if (!has_word_count(fd, word_count, 4, "LOGIN <user> <strada> <numar>") ||
      !check_street_number(fd, words[3]))
    return;

  if (is_logged_in(fd))
  {
    send_error(fd, "DEJA_AUTENTIFICAT", "esti deja autentificat");
    return;
  }

  if (strlen(words[1]) > MAX_USERNAME_LENGTH)
  {
    send_error(fd, "VALOARE_INVALIDA", "numele are maxim 32 de caractere");
    return;
  }

  if (is_username_already_in_use(words[1]))
  {
    send_error(fd, "USER_OCUPAT", "numele este deja folosit");
    return;
  }

  snprintf(sessions[fd].user, sizeof(sessions[fd].user), "%s", words[1]);
  snprintf(sessions[fd].street, sizeof(sessions[fd].street), "%s", words[2]);
  sessions[fd].number = atoi(words[3]);
  sessions[fd].logged_in = true;

  send_ok(fd, "LOGIN");
}

static void handle_viteza(int fd, char *words[], int word_count)
{
  if (check_logged_in(fd) &&
      has_word_count(fd, word_count, 2, "VITEZA <kmh>") &&
      check_speed(fd, words[1]))
    send_ok(fd, "VITEZA");
}

static void handle_muta(int fd, char *words[], int word_count)
{
  if (check_logged_in(fd) &&
      has_word_count(fd, word_count, 3, "MUTA <strada> <numar>") &&
      check_street_number(fd, words[2]))
    send_ok(fd, "MUTA");
}

static void handle_raport(int fd, char *words[], int word_count)
{
  if (check_logged_in(fd) &&
      has_word_count(fd, word_count, 4, "RAPORT <tip> <strada> <numar>") &&
      check_incident_type(fd, words[1]) &&
      check_street_number(fd, words[3]))
    send_ok(fd, "RAPORT");
}

static void handle_abonare(int fd, char *words[], int word_count)
{
  char command[LINE_BUFFER_SIZE];

  if (check_logged_in(fd) &&
      has_word_count(fd, word_count, 2, "ABONARE <categorie>") &&
      check_category(fd, words[1]))
  {
    snprintf(command, sizeof(command), "ABONARE %s", words[1]);
    send_ok(fd, command);
  }
}

static void handle_dezabonare(int fd, char *words[], int word_count)
{
  char command[LINE_BUFFER_SIZE];

  if (check_logged_in(fd) &&
      has_word_count(fd, word_count, 2, "DEZABONARE <categorie>") &&
      check_category(fd, words[1]))
  {
    snprintf(command, sizeof(command), "DEZABONARE %s", words[1]);
    send_ok(fd, command);
  }
}

static void handle_iesire(int fd, int word_count)
{
  if (has_word_count(fd, word_count, 1, "IESIRE"))
  {
    send_ok(fd, "IESIRE");
    sessions[fd].wants_to_leave = true;
  }
}

// imparte linia in cuvinte separate prin spatii si intoarce cate cuvinte sunt
// in words se salveaza doar primele MAX_WORDS, dar le numaram pe toate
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

  send_error(fd, "NEAUTENTIFICAT", "trebuie sa te autentifici mai intai");
  return false;
}

// verifica daca linia are exact cate cuvinte trebuie
// daca nu, trimite EROARE FORMAT cu forma corecta a comenzii
static bool has_word_count(int fd, int word_count, int expected, const char *usage)
{
  char text[LINE_BUFFER_SIZE];

  if (word_count == expected)
    return true;

  snprintf(text, sizeof(text), "folosire: %s", usage);
  send_error(fd, "FORMAT", text);
  return false;
}

// true daca textul e format doar din cifre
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

// true daca word apare in list
static bool is_in_list(const char *word, const char *list[], int list_size)
{
  int i;

  for (i = 0; i < list_size; i++)
    if (strcmp(word, list[i]) == 0)
      return true;

  return false;
}

// numarul de pe strada: intreg >= 1
static bool check_street_number(int fd, const char *text)
{
  if (is_number(text) && atoi(text) >= 1)
    return true;

  send_error(fd, "FORMAT", "numarul strazii trebuie sa fie un intreg >= 1");
  return false;
}

// viteza: numar intre 0 si MAX_SPEED
static bool check_speed(int fd, const char *text)
{
  int speed;

  if (!is_number(text))
  {
    send_error(fd, "FORMAT", "viteza trebuie sa fie un numar");
    return false;
  }

  speed = atoi(text);
  if (speed < 0 || speed > MAX_SPEED)
  {
    send_error(fd, "VALOARE_INVALIDA", "viteza trebuie sa fie intre 0 si 250");
    return false;
  }

  return true;
}

static bool check_incident_type(int fd, const char *type)
{
  if (is_in_list(type, incident_types, INCIDENT_TYPES_COUNT))
    return true;

  send_error(fd, "VALOARE_INVALIDA", "tip de incident necunoscut");
  return false;
}

static bool check_category(int fd, const char *category)
{
  if (is_in_list(category, categories, CATEGORIES_COUNT))
    return true;

  send_error(fd, "CATEGORIE_NECUNOSCUTA", "categoriile sunt vreme, sport, peco");
  return false;
}

// OK <comanda>
static void send_ok(int fd, const char *command)
{
  char reply[LINE_BUFFER_SIZE];

  snprintf(reply, sizeof(reply), "OK %s", command);
  send_line(fd, reply);
}

// EROARE <cod> <text>
void send_error(int fd, const char *code, const char *text)
{
  char reply[LINE_BUFFER_SIZE];

  snprintf(reply, sizeof(reply), "EROARE %s %s", code, text);
  send_line(fd, reply);
}
