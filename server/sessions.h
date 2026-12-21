#ifndef SESSIONS_H
#define SESSIONS_H
#define MAX_USERNAME_LENGTH 32
#define MAX_STREET_NAME_LENGTH 100
#define UNKNOWN_SPEED -1

#include <sys/select.h> // FD_SETSIZE
#include "line_io.h"    // struct line_buffer
#include "protocol.h"
#include <stdbool.h>

// the data the server keeps for each connection
struct session
{
  struct line_buffer incoming;
  bool logged_in;
  char user[MAX_USERNAME_LENGTH + 1];
  char street[MAX_STREET_NAME_LENGTH + 1];
  int number;
  int speed;
  bool subscribed[CATEGORIES_COUNT];
  bool wants_to_leave;
};

// sessions[fd] = the session of the client with descriptor fd
extern struct session sessions[FD_SETSIZE];

void session_reset(int fd);
bool is_logged_in(int fd);
bool is_driver_on_street(int fd, const char *street);
bool is_subscribed(int fd, int category_index);
bool is_username_already_in_use(const char *user);
void session_set_location(int fd, const char *street, int number);
void send_to_all_logged_in(const char *line);
void session_set_speed(int fd, int speed);
void session_set_subscribed(int fd, int category_index, bool subscribed);

#endif
