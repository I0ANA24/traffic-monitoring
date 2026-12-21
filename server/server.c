#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "protocol.h"
#include "line_io.h"
#include "sessions.h"
#include "handlers.h"
#include "messages.h"
#include "db.h"
#include "speed_limit.h"
#include "news.h"

#define LISTEN_BACKLOG 5
#define SELECT_TIMEOUT_SECONDS 1

static int listen_fd;
static fd_set watched_fds;
static int max_fd;
static time_t last_check_time;
static time_t last_news_rotation_time;

static int create_listen_socket(uint16_t port);
static void accept_new_client(void);
static void disconnect_client(int fd);
static bool read_from_client(int fd);
static void close_connection(int fd);
static void forget_old_speeds(time_t now);
static void handle_timer(void);

int main(void)
{
  fd_set ready_fds;
  int fd;
  struct timeval select_timeout;

  // write() returns -1 if the client has closed
  signal(SIGPIPE, SIG_IGN);

  if (!db_open())
    return 1;

  listen_fd = create_listen_socket(SERVER_PORT);
  if (listen_fd < 0)
    return 1;

  FD_ZERO(&watched_fds);
  FD_SET(listen_fd, &watched_fds);
  max_fd = listen_fd;

  printf("[server] Waiting on port %d...\n", SERVER_PORT);
  fflush(stdout);
  last_check_time = time(NULL);
  last_news_rotation_time = last_check_time;

  while (true)
  {
    ready_fds = watched_fds; // copy for select()
    select_timeout.tv_sec = SELECT_TIMEOUT_SECONDS;
    select_timeout.tv_usec = 0;

    if (select(max_fd + 1, &ready_fds, NULL, NULL, &select_timeout) < 0)
    {
      perror("[server] Error in select()");
      return 1;
    }

    if (FD_ISSET(listen_fd, &ready_fds)) // a new client arrives
      accept_new_client();

    for (fd = 0; fd <= max_fd; fd++)
    {
      if (fd != listen_fd && FD_ISSET(fd, &ready_fds)) // the client has something to send
      {
        if (!read_from_client(fd))
          disconnect_client(fd);
      }
    }

    handle_timer();
  }
}

// socket + bind + listen; returns the descriptor or -1 on error
static int create_listen_socket(uint16_t port)
{
  struct sockaddr_in server_addr;
  int socket_fd;
  int reuse_addr = 1;

  if ((socket_fd = socket(AF_INET, SOCK_STREAM, 0)) == -1)
  {
    perror("[server] Error in socket()");
    return -1;
  }

  // allows restarting the server right away on the same port
  setsockopt(socket_fd, SOL_SOCKET, SO_REUSEADDR, &reuse_addr, sizeof(reuse_addr));

  memset(&server_addr, 0, sizeof(server_addr));
  server_addr.sin_family = AF_INET;
  server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
  server_addr.sin_port = htons(port);

  if (bind(socket_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1)
  {
    perror("[server] Error in bind()");
    close(socket_fd);
    return -1;
  }

  if (listen(socket_fd, LISTEN_BACKLOG) == -1)
  {
    perror("[server] Error in listen()");
    close(socket_fd);
    return -1;
  }

  return socket_fd;
}

// accepts a new client and adds it to the list
static void accept_new_client(void)
{
  struct sockaddr_in client_addr;
  socklen_t client_addr_length = sizeof(client_addr);
  int client_fd;

  client_fd = accept(listen_fd, (struct sockaddr *)&client_addr, &client_addr_length);
  if (client_fd < 0)
  {
    perror("[server] Error in accept()");
    return;
  }

  FD_SET(client_fd, &watched_fds);
  if (client_fd > max_fd)
    max_fd = client_fd;
  session_reset(client_fd);

  printf("[server] Client %d connected from %s:%d.\n",
         client_fd, inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));
  fflush(stdout);
}

static void close_connection(int fd)
{
  printf("[server] Client %d disconnected.\n", fd);
  fflush(stdout);
  close(fd);
  FD_CLR(fd, &watched_fds);
  session_reset(fd);
}

static void disconnect_client(int fd)
{
  char street[MAX_STREET_NAME_LENGTH + 1];
  int street_limit_kmh_before;

  if (!is_logged_in(fd))
  {
    close_connection(fd);
    return;
  }

  snprintf(street, sizeof(street), "%s", sessions[fd].street);
  street_limit_kmh_before = get_limit_kmh(street);

  close_connection(fd);
  send_limit_to_street_if_changed(street, street_limit_kmh_before);
}

// reads what the client sent and processes each complete line
// returns true if the connection stays open, false if it has to be closed
static bool read_from_client(int fd)
{
  struct line_buffer *incoming = &sessions[fd].incoming;
  char line[LINE_BUFFER_SIZE];
  ssize_t bytes_read;
  enum line_status status;

  bytes_read = line_buffer_read_from(incoming, fd);
  if (bytes_read < 0)
  {
    perror("[server] Error in read() from client");
    return false;
  }
  if (bytes_read == 0) // the client closed the connection
    return false;

  while ((status = line_buffer_pop_line(incoming, line, sizeof(line))) != LINE_INCOMPLETE)
  {
    if (status == LINE_TOO_LONG)
      send_error(fd, "FORMAT", "message too long");
    else
      process_client_line(fd, line);

    if (sessions[fd].wants_to_leave)
      return false;
  }

  return true;
}

static void forget_old_speeds(time_t now)
{
  int fd;
  int street_limit_kmh_before;

  for (fd = 0; fd <= max_fd; fd++)
  {
    if (!has_old_speed(fd, now))
      continue;

    printf("[server] Client %d has not sent its speed for too long, it is now unknown.\n", fd);
    fflush(stdout);

    street_limit_kmh_before = get_limit_kmh(sessions[fd].street);
    session_forget_speed(fd);
    send_limit_to_street_if_changed(sessions[fd].street, street_limit_kmh_before);
  }
}

static void handle_timer(void)
{
  time_t now = time(NULL);

  if (now == last_check_time)
    return;

  send_limit_if_incidents_expired(last_check_time, now);
  forget_old_speeds(now);
  last_check_time = now;

  if (now - last_news_rotation_time >= NEWS_INTERVAL_SECONDS)
  {
    advance_news();
    send_newest_news_to_subscribers();
    last_news_rotation_time = now;
  }
}
