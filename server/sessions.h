#ifndef SESSIONS_H
#define SESSIONS_H

#include <sys/select.h> // FD_SETSIZE
#include "line_io.h"    // struct line_buffer

// datele pe care serverul le tine pentru fiecare conexiune
struct session
{
    struct line_buffer incoming;
};

// sessions[fd] = sesiunea clientului cu descriptorul fd
extern struct session sessions[FD_SETSIZE];

// goleste sesiunea: la conectarea si la deconectarea unui client
void session_reset(int fd);

#endif
