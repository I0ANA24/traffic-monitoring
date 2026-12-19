#include "line_io.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

void line_buffer_init(struct line_buffer *buffer)
{
  buffer->length = 0;
  buffer->discarding_long_line = false;
}

// removes the first line + '\n'
static void remove_through_newline(struct line_buffer *buffer, const char *newline)
{
  size_t removed_length = (size_t)(newline - buffer->data) + 1;

  buffer->length -= removed_length;
  memmove(buffer->data, newline + 1, buffer->length);
}

// reads from the client
ssize_t line_buffer_read_from(struct line_buffer *buffer, int fd)
{
  size_t free_space = LINE_BUFFER_SIZE - buffer->length;
  ssize_t bytes_read = read(fd, buffer->data + buffer->length, free_space);

  if (bytes_read > 0)
    buffer->length += (size_t)bytes_read;
  return bytes_read;
}

enum line_status line_buffer_pop_line(struct line_buffer *buffer, char *line, size_t line_size)
{
  char *newline = memchr(buffer->data, '\n', buffer->length);
  size_t line_length;
  size_t copy_length;

  // we are in the middle of a line that is too long: we throw away the rest of it
  if (buffer->discarding_long_line)
  {
    if (newline == NULL) // the line continues after what we have in the buffer now
    {
      buffer->length = 0;
      return LINE_INCOMPLETE;
    }

    remove_through_newline(buffer, newline); // we throw away the end of the line, together with \n
    buffer->discarding_long_line = false;
    newline = memchr(buffer->data, '\n', buffer->length);
  }

  if (newline == NULL)
  {
    if (buffer->length == LINE_BUFFER_SIZE) // full buffer without '\n'
    {
      buffer->length = 0;
      buffer->discarding_long_line = true;
      return LINE_TOO_LONG;
    }
    return LINE_INCOMPLETE;
  }

  line_length = (size_t)(newline - buffer->data);
  copy_length = (line_length < line_size - 1) ? line_length : line_size - 1;
  memcpy(line, buffer->data, copy_length);
  line[copy_length] = '\0';

  remove_through_newline(buffer, newline);
  return LINE_READY;
}

int send_line(int fd, const char *text)
{
  char message[MAX_LINE_LENGTH + 2]; // text + \n + \0
  size_t total_length;
  size_t bytes_sent = 0;
  ssize_t bytes_written;

  snprintf(message, sizeof(message), "%.*s\n", MAX_LINE_LENGTH, text);
  total_length = strlen(message);

  // write() can write less than we asked for, so we repeat until everything is sent
  while (bytes_sent < total_length)
  {
    bytes_written = write(fd, message + bytes_sent, total_length - bytes_sent);
    if (bytes_written < 0)
    {
      if (errno == EINTR) // interrupted by a signal before writing anything: we try again
        continue;
      perror("[send_line] Error in write()");
      return -1;
    }
    bytes_sent += (size_t)bytes_written;
  }
  return 0;
}
