// Екрани. Тут лише малювання в gfx_buf, без заліза.
#pragma once
#include <stdbool.h>
#include <time.h>

typedef enum { SCREEN_TREE, SCREEN_COUNTDOWN, SCREEN_FORTUNE, SCREEN_COUNT } screen_t;

typedef struct {
    struct tm now;          // місцевий час
    long      left_s;       // секунд до Нового року
    int       next_year;    // який рік настане
    bool      exact;        // час узято з інтернету
} moment_t;

void scenes_init(void);
void scene_tree(int frame, const moment_t *m);
void scene_countdown(int frame, const moment_t *m);
void scene_new_fortune(void);            // витягнути нове передбачення
void scene_fortune(int frame);
void scene_fireworks(int frame, int year);
void scene_toast(const char *text);      // підпис поверх екрана, унизу
int  scene_fortunes_count(void);
const char *scene_fortune_line(int n, int line);
