#ifndef LINE_IO_H
#define LINE_IO_H

#include <stdbool.h>
#include <sys/types.h>

#include "protocol.h"

// linia + '\n'
#define LINE_BUFFER_SIZE (MAX_LINE_LENGTH + 1)

struct line_buffer
{
  char data[LINE_BUFFER_SIZE];
  size_t length;             // cati octeti sunt acum in data
  bool discarding_long_line; // true = suntem in mijlocul unei linii prea lungi si
                                // aruncam tot ce vine pana la urmatorul '\n'
};

// rezultatul lui line_buffer_pop_line
enum line_status
{
  LINE_READY,      // am scos o linie completa
  LINE_INCOMPLETE, // asteptam mai multi octeti
  LINE_TOO_LONG    // aruncam pana la '\n'
};

// goleste bufferul (de ex pentru un client nou)
void line_buffer_init(struct line_buffer *buffer);

// citim din client
ssize_t line_buffer_read_from(struct line_buffer *buffer, int fd);

// obtine prima linie completa
enum line_status line_buffer_pop_line(struct line_buffer *buffer, char *line, size_t line_size);

// 0 = succes, -1 = eroare
int send_line(int fd, const char *text);

#endif
