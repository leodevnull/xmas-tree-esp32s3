#include "rtttl.h"

#include <ctype.h>
#include <math.h>
#include <string.h>

static int number(const char **p)
{
    int n = 0;
    while (isdigit((unsigned char)**p)) {
        int d = *(*p)++ - '0';
        if (n < 10000) n = n * 10 + d;  // мелодії вводять люди, тож без переповнення
    }
    return n;
}

// Формат: "Назва:d=4,o=6,b=200:ноти,через,кому"
bool rtttl_open(rtttl_t *r, const char *song)
{
    r->dur = 4;
    r->oct = 6;
    r->bpm = 63;
    const char *p = strchr(song, ':');
    if (!p) return false;
    p++;
    while (*p && *p != ':') {
        char key = tolower((unsigned char)*p);
        if (isalpha((unsigned char)key) && p[1] == '=') {
            p += 2;
            int v = number(&p);
            if (v > 0) {
                if (key == 'd') r->dur = v;
                if (key == 'o') r->oct = v;
                if (key == 'b') r->bpm = v;
            }
        } else {
            p++;
        }
    }
    if (*p != ':') return false;
    r->p = p + 1;
    return true;
}

bool rtttl_next(rtttl_t *r, int *freq_hz, int *ms)
{
    while (*r->p == ',' || isspace((unsigned char)*r->p)) r->p++;
    if (!*r->p) return false;

    int dur = number(&r->p);
    if (dur <= 0) dur = r->dur;

    static const int semitone[7] = {9, 11, 0, 2, 4, 5, 7};  // a b c d e f g
    int note = -1;
    char c = tolower((unsigned char)*r->p);
    if (c >= 'a' && c <= 'g') note = semitone[c - 'a'];
    else if (c == 'h') note = 11;
    else if (c != 'p') return false;  // незрозумілий символ: зупиняємось
    r->p++;
    if (*r->p == '#') { note++; r->p++; }

    bool dot = false;
    if (*r->p == '.') { dot = true; r->p++; }
    int oct = number(&r->p);
    if (oct <= 0) oct = r->oct;
    if (*r->p == '.') { dot = true; r->p++; }

    *ms = 4 * 60000 / r->bpm / dur;  // чверть = 60000 / bpm
    if (dot) *ms += *ms / 2;
    // Ля 4-ї октави = 440 Гц, кожен півтон це множник 2^(1/12)
    *freq_hz = note < 0 ? 0 : (int)lroundf(440.0f * powf(2.0f, (note - 9) / 12.0f + (oct - 4)));
    return true;
}

const char *rtttl_check(const char *song)
{
    rtttl_t r;
    int freq, ms, notes = 0;
    if (!rtttl_open(&r, song)) return song;
    if (r.oct > 8) return song;
    while (1) {
        while (*r.p == ',' || isspace((unsigned char)*r.p)) r.p++;
        const char *at = r.p;
        if (!*at) return notes ? NULL : at;
        if (!rtttl_next(&r, &freq, &ms)) return at;
        // Межі, які точно витягне таймер п'єзо, і розумна довжина ноти
        if (freq && (freq < 100 || freq > 10000)) return at;
        if (ms < 5 || ms > 20000) return at;
        if (*r.p && *r.p != ',' && !isspace((unsigned char)*r.p)) return at;
        if (freq) notes++;
    }
}
