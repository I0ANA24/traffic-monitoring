#ifndef COMMANDS_H
#define COMMANDS_H

// recognizes the command by its first word and replies to the client
void process_client_line(int fd, const char *line);

// ERROR <code> <text>
void send_error(int fd, const char *code, const char *text);

#endif
