#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "line_io.h"
#include "protocol.h"

#define SELECT_TIMEOUT_SECONDS 1
#define DEFAULT_SPEED 50
#define INVALID_SPEED -1

static int connect_to_server(const char *ip, int port);
static void send_speed_automatically(int sd, int speed);
static int parse_typed_speed(const char *line);

int main(int argc, char *argv[])
{
  int sd;
  fd_set read_fds;
  struct line_buffer keyboard; // what the user typed and we have not sent yet
  struct line_buffer from_server; // what the server sent and we have not printed yet
  char line[LINE_BUFFER_SIZE];
  ssize_t bytes_read;
  enum line_status status;
  struct timeval select_timeout;
  bool logged_in = false;
  int current_speed = DEFAULT_SPEED;
  int typed_speed;
  time_t next_speed_update_time = 0;

  if (argc != 3)
  {
    printf("Usage: %s <server_address> <port>\n", argv[0]);
    return 1;
  }

  sd = connect_to_server(argv[1], atoi(argv[2]));
  if (sd < 0)
    return 1;

  printf("[client] Connected to the server.\n");
  fflush(stdout);

  line_buffer_init(&keyboard);
  line_buffer_init(&from_server);

  while (1)
  {
    FD_ZERO(&read_fds);
    FD_SET(0, &read_fds); // the descriptor for the keyboard
    FD_SET(sd, &read_fds); // the socket to the server
    select_timeout.tv_sec = SELECT_TIMEOUT_SECONDS;
    select_timeout.tv_usec = 0;

    if (select(sd + 1, &read_fds, NULL, NULL, &select_timeout) < 0)
    {
      perror("[client] Error in select()");
      break;
    }

    if (FD_ISSET(sd, &read_fds)) // the server sent something
    {
      bytes_read = line_buffer_read_from(&from_server, sd);
      if (bytes_read < 0)
      {
        perror("[client] Error in read() from server");
        break;
      }
      if (bytes_read == 0)
      {
        printf("[client] The server closed the connection.\n");
        fflush(stdout);
        break;
      }

      while ((status = line_buffer_pop_line(&from_server, line, sizeof(line))) != LINE_INCOMPLETE)
      {
        if (status == LINE_READY)
        {
          printf("[server] %s\n", line);
          fflush(stdout);

          if (strcmp(line, "OK LOGIN") == 0)
          {
            logged_in = true;
            next_speed_update_time = time(NULL);
          }
        }
      }
    }

    if (FD_ISSET(0, &read_fds)) // the user typed something
    {
      bytes_read = line_buffer_read_from(&keyboard, 0);
      if (bytes_read <= 0) 
        break;

      while ((status = line_buffer_pop_line(&keyboard, line, sizeof(line))) != LINE_INCOMPLETE)
      {
        if (status == LINE_TOO_LONG)
        {
          printf("[client] The message is too long, it was not sent.\n");
          fflush(stdout);
        }
        else
        {
          send_line(sd, line);

          typed_speed = parse_typed_speed(line);
          if (typed_speed != INVALID_SPEED)
          {
            current_speed = typed_speed;
            next_speed_update_time = time(NULL) + SPEED_UPDATE_INTERVAL_SECONDS;
            printf("[client] The automatic speed is now %d km/h.\n", current_speed);
            fflush(stdout);
          }
        }
      }
    }

    if (logged_in && time(NULL) >= next_speed_update_time)
    {
      send_speed_automatically(sd, current_speed);
      next_speed_update_time = time(NULL) + SPEED_UPDATE_INTERVAL_SECONDS;
    }
  }

  close(sd);
  return 0;
}

static int connect_to_server(const char *ip, int port)
{
  struct sockaddr_in server;
  int sd;

  if ((sd = socket(AF_INET, SOCK_STREAM, 0)) == -1)
  {
    perror("[client] Error in socket()");
    return -1;
  }

  memset(&server, 0, sizeof(server));
  server.sin_family = AF_INET;
  server.sin_addr.s_addr = inet_addr(ip);
  server.sin_port = htons(port);

  if (connect(sd, (struct sockaddr *)&server, sizeof(server)) == -1)
  {
    perror("[client] Error in connect()");
    close(sd);
    return -1;
  }

  return sd;
}

static void send_speed_automatically(int sd, int speed)
{
  char message[LINE_BUFFER_SIZE];

  snprintf(message, sizeof(message), "SPEED %d", speed);
  send_line(sd, message);

  printf("[client] Sent automatically: %s\n", message);
  fflush(stdout);
}

static int parse_typed_speed(const char *line)
{
  char copy[LINE_BUFFER_SIZE];
  char *command;
  char *speed_text;
  int speed;

  snprintf(copy, sizeof(copy), "%s", line);
  command = strtok(copy, " ");
  speed_text = strtok(NULL, " ");

  if (command == NULL || strcmp(command, "SPEED") != 0 ||
      speed_text == NULL || strtok(NULL, " ") != NULL)
    return INVALID_SPEED;

  if (strspn(speed_text, "0123456789") != strlen(speed_text))
    return INVALID_SPEED;

  speed = atoi(speed_text);
  if (speed > MAX_SPEED)
    return INVALID_SPEED;

  return speed;
}
