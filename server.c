#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <signal.h>
#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "protocol.h"
#include "line_io.h"

#define LISTEN_BACKLOG 5
#define MAX_WORDS 5 // RAPORT <tip> <strada> <numar> are cele mai multe cuvinte (4)
#define MAX_SPEED 250
#define INCIDENT_TYPES_COUNT 5
#define CATEGORIES_COUNT 3

static const char *incident_types[INCIDENT_TYPES_COUNT] = {"accident", "blocaj", "lucrari", "politie", "obstacol"};
static const char *categories[CATEGORIES_COUNT] = {"vreme", "sport", "peco"};

struct client
{
  struct line_buffer incoming;
};

static int listen_fd;
static fd_set watched_fds;
static int max_fd;
static struct client clients[FD_SETSIZE]; // clients[fd] = clientul cu descriptorul fd

static int create_listen_socket(uint16_t port);
static void accept_new_client(void);
static void disconnect_client(int fd);
static bool read_from_client(int fd);
static void process_client_line(int fd, const char *line);
static int split_words(char *line, char *words[]);
static bool has_word_count(int fd, int word_count, int expected, const char *usage);
static bool is_number(const char *text);
static bool is_in_list(const char *word, const char *list[], int list_size);
static bool check_street_number(int fd, const char *text);
static bool check_speed(int fd, const char *text);
static bool check_incident_type(int fd, const char *type);
static bool check_category(int fd, const char *category);
static void send_ok(int fd, const char *command);
static void send_error(int fd, const char *code, const char *text);

int main(void)
{
  fd_set ready_fds;
  int fd;

  // write() intoarce -1 daca clientul s-a inchis
  signal(SIGPIPE, SIG_IGN);

  listen_fd = create_listen_socket(SERVER_PORT);
  if (listen_fd < 0)
    return 1;

  FD_ZERO(&watched_fds);
  FD_SET(listen_fd, &watched_fds);
  max_fd = listen_fd;

  printf("[server] Asteptam la portul %d...\n", SERVER_PORT);
  fflush(stdout);

  while (true)
  {
    ready_fds = watched_fds; // copie pentru select()

    if (select(max_fd + 1, &ready_fds, NULL, NULL, NULL) < 0)
    {
      perror("[server] Eroare la select()");
      return 1;
    }

    if (FD_ISSET(listen_fd, &ready_fds)) // ajunge un nou client
      accept_new_client();

    for (fd = 0; fd <= max_fd; fd++)
    {
      if (fd != listen_fd && FD_ISSET(fd, &ready_fds)) // clientul are ceva de transmis
      {
        if (!read_from_client(fd))
          disconnect_client(fd);
      }
    }
  }
}

// socket + bind + listen; intoarce descriptorul sau -1 la eroare
static int create_listen_socket(uint16_t port)
{
  struct sockaddr_in server_addr;
  int socket_fd;
  int reuse_addr = 1;

  if ((socket_fd = socket(AF_INET, SOCK_STREAM, 0)) == -1)
  {
    perror("[server] Eroare la socket()");
    return -1;
  }

  // permite repornirea serverului imediat pe acelasi port
  setsockopt(socket_fd, SOL_SOCKET, SO_REUSEADDR, &reuse_addr, sizeof(reuse_addr));

  memset(&server_addr, 0, sizeof(server_addr));
  server_addr.sin_family = AF_INET;
  server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
  server_addr.sin_port = htons(port);

  if (bind(socket_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1)
  {
    perror("[server] Eroare la bind()");
    close(socket_fd);
    return -1;
  }

  if (listen(socket_fd, LISTEN_BACKLOG) == -1)
  {
    perror("[server] Eroare la listen()");
    close(socket_fd);
    return -1;
  }

  return socket_fd;
}

// accepta un client nou si il adauga in lista
static void accept_new_client(void)
{
  struct sockaddr_in client_addr;
  socklen_t client_addr_length = sizeof(client_addr);
  int client_fd;

  client_fd = accept(listen_fd, (struct sockaddr *)&client_addr, &client_addr_length);
  if (client_fd < 0)
  {
    perror("[server] Eroare la accept()");
    return;
  }

  FD_SET(client_fd, &watched_fds);
  if (client_fd > max_fd)
    max_fd = client_fd;
  line_buffer_init(&clients[client_fd].incoming);

  printf("[server] S-a conectat clientul %d, de la %s:%d.\n",
         client_fd, inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));
  fflush(stdout);
}

static void disconnect_client(int fd)
{
  printf("[server] S-a deconectat clientul %d.\n", fd);
  fflush(stdout);
  close(fd);
  FD_CLR(fd, &watched_fds);
}

// citeste ce a trimis clientul si proceseaza fiecare linie completa
// intoarce true daca conexiunea ramane deschisa, false daca trebuie inchisa
static bool read_from_client(int fd)
{
  struct line_buffer *incoming = &clients[fd].incoming;
  char line[LINE_BUFFER_SIZE];
  ssize_t bytes_read;
  enum line_status status;

  bytes_read = line_buffer_read_from(incoming, fd);
  if (bytes_read < 0)
  {
    perror("[server] Eroare la read() de la client");
    return false;
  }
  if (bytes_read == 0) // clientul a inchis conexiunea
    return false;

  while ((status = line_buffer_pop_line(incoming, line, sizeof(line))) != LINE_INCOMPLETE)
  {
    if (status == LINE_TOO_LONG)
      send_error(fd, "FORMAT", "mesaj prea lung");
    else
      process_client_line(fd, line);
  }

  return true;
}

// recunoaste comanda dupa primul cuvant si raspunde clientului
static void process_client_line(int fd, const char *line)
{
  char copy[LINE_BUFFER_SIZE]; // strtok modifica sirul, asa ca lucram pe o copie
  char *words[MAX_WORDS];
  int word_count;
  char command[LINE_BUFFER_SIZE]; // pentru OK ABONARE <categorie>

  printf("[server] Clientul %d a trimis: %s\n", fd, line);
  fflush(stdout);

  strcpy(copy, line);
  word_count = split_words(copy, words);
  if (word_count == 0) // linie goala
    return;

  if (strcmp(words[0], "LOGIN") == 0)
  {
    if (has_word_count(fd, word_count, 4, "LOGIN <user> <strada> <numar>") &&
        check_street_number(fd, words[3]))
      send_ok(fd, "LOGIN");
  }
  else if (strcmp(words[0], "VITEZA") == 0)
  {
    if (has_word_count(fd, word_count, 2, "VITEZA <kmh>") &&
        check_speed(fd, words[1]))
      send_ok(fd, "VITEZA");
  }
  else if (strcmp(words[0], "MUTA") == 0)
  {
    if (has_word_count(fd, word_count, 3, "MUTA <strada> <numar>") &&
        check_street_number(fd, words[2]))
      send_ok(fd, "MUTA");
  }
  else if (strcmp(words[0], "RAPORT") == 0)
  {
    if (has_word_count(fd, word_count, 4, "RAPORT <tip> <strada> <numar>") &&
        check_incident_type(fd, words[1]) &&
        check_street_number(fd, words[3]))
      send_ok(fd, "RAPORT");
  }
  else if (strcmp(words[0], "ABONARE") == 0)
  {
    if (has_word_count(fd, word_count, 2, "ABONARE <categorie>") &&
        check_category(fd, words[1]))
    {
      snprintf(command, sizeof(command), "ABONARE %s", words[1]);
      send_ok(fd, command);
    }
  }
  else if (strcmp(words[0], "DEZABONARE") == 0)
  {
    if (has_word_count(fd, word_count, 2, "DEZABONARE <categorie>") &&
        check_category(fd, words[1]))
    {
      snprintf(command, sizeof(command), "DEZABONARE %s", words[1]);
      send_ok(fd, command);
    }
  }
  else if (strcmp(words[0], "IESIRE") == 0)
  {
    if (has_word_count(fd, word_count, 1, "IESIRE"))
      send_ok(fd, "IESIRE");
  }
  else
    send_error(fd, "COMANDA_NECUNOSCUTA", "comanda necunoscuta");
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
static void send_error(int fd, const char *code, const char *text)
{
  char reply[LINE_BUFFER_SIZE];

  snprintf(reply, sizeof(reply), "EROARE %s %s", code, text);
  send_line(fd, reply);
}
