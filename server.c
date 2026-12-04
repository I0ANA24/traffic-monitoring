#include <sys/types.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <unistd.h>
#include <errno.h>
#include <stdio.h>
#include <arpa/inet.h>
#include <string.h>
#include <sys/select.h>

#define PORT 2728
#define MAX_LINE 256
#define BUF_SIZE (MAX_LINE + 1)

struct client
{
  char buf[BUF_SIZE];
  int len;
};

struct client clients[FD_SETSIZE];

extern int errno;
int handle_client(int fd);
void process_line(int fd, char *line);
int send_line(int fd, const char *text);

char *conv_addr(struct sockaddr_in address)
{
  static char str[25];
  char port[7];

  strcpy(str, inet_ntoa(address.sin_addr));

  bzero(port, 7);
  sprintf(port, ":%d", ntohs(address.sin_port));
  strcat(str, port);
  return (str);
}

int main()
{
  struct sockaddr_in server;
  struct sockaddr_in from;
  fd_set readfds;
  fd_set actfds;
  struct timeval tv;
  int sd, client;
  int optval = 1;
  int fd;
  int nfds;
  int len;

  if ((sd = socket(AF_INET, SOCK_STREAM, 0)) == -1)
  {
    perror("[server] Eroare la socket().\n");
    return errno;
  }

  setsockopt(sd, SOL_SOCKET, SO_REUSEADDR, &optval, sizeof(optval));

  bzero(&server, sizeof(server));

  server.sin_family = AF_INET;
  server.sin_addr.s_addr = htonl(INADDR_ANY);
  server.sin_port = htons(PORT);

  if (bind(sd, (struct sockaddr *)&server, sizeof(struct sockaddr)) == -1)
  {
    perror("[server] Eroare la bind().\n");
    return errno;
  }

  if (listen(sd, 5) == -1)
  {
    perror("[server] Eroare la listen().\n");
    return errno;
  }

  FD_ZERO(&actfds);
  FD_SET(sd, &actfds);

  nfds = sd;

  printf("[server] Asteptam la portul %d...\n", PORT);
  fflush(stdout);

  while (1)
  {
    bcopy((char *)&actfds, (char *)&readfds, sizeof(readfds));

    if (select(nfds + 1, &readfds, NULL, NULL, NULL) < 0)
    {
      perror("[server] Eroare la select().\n");
      return errno;
    }

    if (FD_ISSET(sd, &readfds))
    {
      len = sizeof(from);
      bzero(&from, sizeof(from));

      client = accept(sd, (struct sockaddr *)&from, &len);

      if (client < 0)
      {
        perror("[server] Eroare la accept().\n");
        continue;
      }

      if (nfds < client)
        nfds = client;

      FD_SET(client, &actfds);
      clients[client].len = 0;

      printf("[server] S-a conectat clientul cu descriptorul %d, de la adresa %s.\n", client, conv_addr(from));
      fflush(stdout);
    }

    for (fd = 0; fd <= nfds; fd++)
    {
      if (fd != sd && FD_ISSET(fd, &readfds))
      {
        if (handle_client(fd) <= 0)
        {
          printf("[server] S-a deconectat clientul cu descriptorul %d.\n", fd);
          fflush(stdout);
          close(fd);
          FD_CLR(fd, &actfds);
        }
      }
    }
  }
}

int handle_client(int fd)
{
  struct client *c = &clients[fd];
  int bytes;
  char *start;
  char *nl;
  int rest;

  bytes = read(fd, c->buf + c->len, BUF_SIZE - c->len);
  if (bytes < 0)
  {
    perror("[server] Eroare la read() de la client.\n");
    return -1;
  }
  if (bytes == 0)
    return 0;

  c->len += bytes;

  start = c->buf;
  while ((nl = memchr(start, '\n', c->buf + c->len - start)) != NULL)
  {
    *nl = '\0';
    process_line(fd, start);
    start = nl + 1;
  }

  rest = c->buf + c->len - start;
  memmove(c->buf, start, rest);
  c->len = rest;

  if (c->len == BUF_SIZE)
  {
    send_line(fd, "EROARE FORMAT mesaj prea lung");
    c->len = 0;
  }

  return bytes;
}

void process_line(int fd, char *line)
{
  char reply[BUF_SIZE];

  printf("[server] Clientul %d a trimis: %s\n", fd, line);
  fflush(stdout);

  snprintf(reply, sizeof(reply), "ECHO %s", line);
  send_line(fd, reply);
}

int send_line(int fd, const char *text)
{
  char out[MAX_LINE + 2]; /* text + '\n' + '\0' */

  snprintf(out, sizeof(out), "%.*s\n", MAX_LINE, text);

  if (write(fd, out, strlen(out)) < 0)
  {
    perror("[server] Eroare la write() catre client.\n");
    return -1;
  }
  
  return 0;
}