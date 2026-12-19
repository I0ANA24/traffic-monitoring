#ifndef SESSIONS_H
#define SESSIONS_H
#define MAX_USERNAME_LENGTH 32
#define MAX_STREET_NAME_LENGTH 100

#include <sys/select.h> // FD_SETSIZE
#include "line_io.h"    // struct line_buffer
#include <stdbool.h>

// datele pe care serverul le tine pentru fiecare conexiune
struct session
{
  struct line_buffer incoming;
  bool logged_in;
  char user[MAX_USERNAME_LENGTH + 1];
  char street[MAX_STREET_NAME_LENGTH + 1];
  int number;
};

// sessions[fd] = sesiunea clientului cu descriptorul fd
extern struct session sessions[FD_SETSIZE];

// goleste sesiunea: la conectarea si la deconectarea unui client
void session_reset(int fd);

// true daca un client autentificat are deja numele user
bool is_user_connected(const char *user);

#endif
