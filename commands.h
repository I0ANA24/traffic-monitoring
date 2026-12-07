#ifndef COMMANDS_H
#define COMMANDS_H

// recunoaste comanda dupa primul cuvant si raspunde clientului
void process_client_line(int fd, const char *line);

// EROARE <cod> <text>
void send_error(int fd, const char *code, const char *text);

#endif
