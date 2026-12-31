#include "text.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

// Один символ UTF-8. Биті байти пропускає. 0 = кінець рядка.
static uint32_t next_cp(const char **s)
{
    const uint8_t *p = (const uint8_t *)*s;
    while (*p) {
        int n = *p < 0x80 ? 0 : (*p & 0xE0) == 0xC0 ? 1 : (*p & 0xF0) == 0xE0 ? 2 : (*p & 0xF8) == 0xF0 ? 3 : -1;
        if (n < 0) { p++; continue; }
        uint32_t cp = n == 0 ? *p : *p & (0x3F >> n);
        int i = 1;
        for (; i <= n && (p[i] & 0xC0) == 0x80; i++) cp = cp << 6 | (p[i] & 0x3F);
        p += i;
        if (i <= n) continue;  // символ обірвано
        *s = (const char *)p;
        return cp;
    }
    *s = (const char *)p;
    return 0;
}

static bool in_font(uint32_t cp)
{
    static const uint16_t extra[] = {0x406, 0x456, 0x407, 0x457, 0x404, 0x454, 0x490, 0x491};
    if ((cp >= 32 && cp < 127) || (cp >= 0x410 && cp <= 0x44F)) return true;
    for (int i = 0; i < 8; i++) if (cp == extra[i]) return true;
    return false;
}

typedef struct { char *out; size_t size, len; int chars, max; uint32_t last; } sink_t;

static bool put(sink_t *k, uint32_t cp)
{
    size_t n = cp < 0x80 ? 1 : 2;  // у шрифті лише ASCII та кирилиця
    if (k->chars >= k->max || k->len + n >= k->size) return false;
    if (n == 1) k->out[k->len++] = (char)cp;
    else {
        k->out[k->len++] = (char)(0xC0 | cp >> 6);
        k->out[k->len++] = (char)(0x80 | (cp & 0x3F));
    }
    k->chars++;
    k->last = cp;
    return true;
}

int text_clean(char *out, size_t size, const char *in, int max_chars)
{
    sink_t k = {.out = out, .size = size, .max = max_chars, .last = ' '};
    uint32_t cp;
    bool room = true;
    while (room && (cp = next_cp(&in))) {
        // Телефони Apple інколи шлють «й» та «ї» як дві окремі частини
        if ((cp == 0x306 || cp == 0x308) && k.len >= 2) {
            uint32_t whole = cp == 0x306 ? (k.last == 0x438 ? 0x439 : k.last == 0x418 ? 0x419 : 0)
                                         : (k.last == 0x456 ? 0x457 : k.last == 0x406 ? 0x407 : 0);
            if (whole) {
                k.len -= 2;
                k.chars--;
                put(&k, whole);
            }
            continue;
        }
        // Невидимі частини емодзі: накладні знаки, з'єднувачі, варіанти, колір шкіри
        if ((cp >= 0x300 && cp <= 0x36F) || (cp >= 0x200B && cp <= 0x200F) || cp == 0x2060 || cp == 0xFEFF ||
            (cp >= 0xFE00 && cp <= 0xFE0F) || cp == 0x20E3 || (cp >= 0x1F3FB && cp <= 0x1F3FF) || cp == 0xAD) continue;
        if (cp < 32 || cp == 127 || cp == 0xA0 || (cp >= 0x2000 && cp <= 0x200A) || cp == 0x2028 || cp == 0x2029 || cp == 0x202F) cp = ' ';
        else if (cp == 0x2018 || cp == 0x2019 || cp == 0x2BC || cp == 0x201B) cp = '\'';
        else if (cp == 0xAB || cp == 0xBB || (cp >= 0x201C && cp <= 0x201F)) cp = '"';
        else if (cp >= 0x2010 && cp <= 0x2015) cp = '-';
        else if (cp == 0x451) cp = 0x435;  // російські ё та Ё
        else if (cp == 0x401) cp = 0x415;
        else if (cp == 0x2026) {
            room = put(&k, '.') && put(&k, '.') && put(&k, '.');
            continue;
        } else if (!in_font(cp)) cp = '*';
        if (cp == ' ' && k.last == ' ') continue;
        room = put(&k, cp);
    }
    while (k.len > 0 && out[k.len - 1] == ' ') { k.len--; k.chars--; }
    if (size) out[k.len] = 0;
    return k.chars;
}

int text_len(const char *s)
{
    int n = 0;
    for (; *s; s++) if ((*s & 0xC0) != 0x80) n++;
    return n;
}

static size_t bytes_of(const char *s, int chars)  // скільки байтів займають перші chars літер
{
    size_t i = 0;
    while (s[i] && chars-- > 0) {
        i++;
        while ((s[i] & 0xC0) == 0x80) i++;
    }
    return i;
}

int text_wrap(const char *s, int width, char lines[][TEXT_LINE], int max_lines)
{
    int n = 0;
    if (width > (TEXT_LINE - 1) / 2) width = (TEXT_LINE - 1) / 2;
    while (*s == ' ') s++;
    while (*s) {
        size_t end = bytes_of(s, width);
        if (s[end] && s[end] != ' ') {  // слово не вмістилося: відступаємо до пробілу
            size_t cut = end;
            while (cut > 0 && s[cut] != ' ') cut--;
            if (cut > 0) end = cut;
        }
        if (n < max_lines) {
            memcpy(lines[n], s, end);
            while (end > 0 && lines[n][end - 1] == ' ') end--;
            lines[n][end] = 0;
        }
        n++;
        s += end;
        while (*s == ' ') s++;
    }
    return n;
}
