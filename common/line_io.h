#ifndef LINE_IO_H
#define LINE_IO_H

#include <stdbool.h>
#include <sys/types.h>

#include "protocol.h"

// the line + '\n'
#define LINE_BUFFER_SIZE (MAX_LINE_LENGTH + 1)

struct line_buffer
{
  char data[LINE_BUFFER_SIZE];
  size_t length;             // how many bytes are in data right now
  bool discarding_long_line; // true = we are in the middle of a line that is too long and
                                // we throw away everything until the next '\n'
};

// the result of line_buffer_pop_line
enum line_status
{
  LINE_READY,      // we took out a complete line
  LINE_INCOMPLETE, // we are waiting for more bytes
  LINE_TOO_LONG    // we throw away until '\n'
};

// empties the buffer (e.g. for a new client)
void line_buffer_init(struct line_buffer *buffer);

// reads from the client
ssize_t line_buffer_read_from(struct line_buffer *buffer, int fd);

// gets the first complete line
enum line_status line_buffer_pop_line(struct line_buffer *buffer, char *line, size_t line_size);

// 0 = success, -1 = error
int send_line(int fd, const char *text);

#endif
