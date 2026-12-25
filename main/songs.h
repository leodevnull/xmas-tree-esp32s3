// Початкові мелодії. Діють, доки список не змінено через веб-сторінку. Додайте свою: знайдіть будь-яку в форматі RTTTL і допишіть рядок.
// Перше поле показується на екрані (до 19 символів).
#pragma once

static const struct { const char *title; const char *rtttl; } DEFAULT_SONGS[] = {
    // М. Леонтович, головний мотив
    {"Щедрик",
     "Shchedryk:d=4,o=6,b=170:"
     "a#,8a,8a#,g,a#,8a,8a#,g,a#,8a,8a#,g,a#,8a,8a#,g,"
     "a#5,8a5,8a#5,g5,a#5,8a5,8a#5,g5,a#5,8a5,8a#5,g5,a#5,8a5,8a#5,g5,"
     "a#,8a,8a#,g,a#,8a,8a#,g,a#,8a,8a#,g,a#,8a,8a#,g,2g."},
    // Дж. Пірпонт, приспів
    {"Jingle Bells",
     "Jingle:d=4,o=6,b=200:"
     "e,e,2e,e,e,2e,e,g,c.,8d,1e,f,f,f.,8f,f,e,e,8e,8e,e,d,d,e,2d,2g,"
     "e,e,2e,e,e,2e,e,g,c.,8d,1e,f,f,f.,8f,f,e,e,8e,8e,g,g,f,d,1c"},
    {"We Wish You",
     "WeWish:d=4,o=6,b=180:"
     "d,g,8g,8a,8g,8f#,e,e,e,a,8a,8b,8a,8g,f#,d,d,b,8b,8c7,8b,8a,g,e,8d,8d,e,a,f#,2g,"
     "d,g,g,g,2f#,f#,g,f#,e,2d,a,b,a,g,d7,d,8d,8d,e,a,f#,2g."},
    // Ф. Грубер
    {"Тиха ніч",
     "Silent:d=4,o=6,b=110:"
     "g.,8a,g,2e.,g.,8a,g,2e.,2d7,d7,2b.,2c7,c7,2g.,"
     "2a,a,c.7,8b,a,g.,8a,g,2e.,2a,a,c.7,8b,a,g.,8a,g,2e.,"
     "2d7,d7,f.7,8d7,b,2c.7,2e.7,c7,g,e,g.,8f,d,2c."},
};
#define DEFAULT_SONG_COUNT ((int)(sizeof(DEFAULT_SONGS) / sizeof(DEFAULT_SONGS[0])))
#define DEFAULT_HOLIDAY_SONG 1  // грає опівночі
