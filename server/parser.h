#ifndef PARSER_H
#define PARSER_H

#include <stdbool.h>

#define MAX_WORDS 5 // REPORT <type> <street> <number> has the most words (4)

int split_words(char *line, char *words[]);
bool check_logged_in(int fd);
bool has_word_count(int fd, int word_count, int expected, const char *usage);
bool check_location(int fd, const char *street, const char *number_text);
bool check_speed(int fd, const char *text);
bool check_incident_type(int fd, const char *type);
bool check_category(int fd, const char *category);

#endif
