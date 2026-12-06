#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int connect_to_server(const char *ip, int port);

int main(int argc, char *argv[])
{
  int sd;

  if (argc != 3)
  {
    printf("Sintaxa: %s <adresa_server> <port>\n", argv[0]);
    return 1;
  }

  sd = connect_to_server(argv[1], atoi(argv[2]));
  if (sd < 0)
    return 1;

  printf("[client] Conectat la server.\n");
  fflush(stdout);

  close(sd);
  return 0;
}

static int connect_to_server(const char *ip, int port)
{
  struct sockaddr_in server;
  int sd;

  if ((sd = socket(AF_INET, SOCK_STREAM, 0)) == -1)
  {
    perror("[client] Eroare la socket()");
    return -1;
  }

  memset(&server, 0, sizeof(server));
  server.sin_family = AF_INET;
  server.sin_addr.s_addr = inet_addr(ip);
  server.sin_port = htons(port);

  if (connect(sd, (struct sockaddr *)&server, sizeof(server)) == -1)
  {
    perror("[client] Eroare la connect()");
    close(sd);
    return -1;
  }

  return sd;
}
