#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "line_io.h"

static int connect_to_server(const char *ip, int port);

int main(int argc, char *argv[])
{
  int sd;
  fd_set read_fds;
  struct line_buffer keyboard; // what the user typed and we have not sent yet
  struct line_buffer from_server; // what the server sent and we have not printed yet
  char line[LINE_BUFFER_SIZE];
  ssize_t bytes_read;
  enum line_status status;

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

    if (select(sd + 1, &read_fds, NULL, NULL, NULL) < 0)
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
          send_line(sd, line);
      }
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
