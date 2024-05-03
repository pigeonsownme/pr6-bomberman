#ifndef CLIENT_H
#define CLIENT_H
#include "game.h"
#define TEXT_SIZE 255

typedef struct line {
    char data[TEXT_SIZE];
    int cursor;
} line;
Action control(line* l);
#endif