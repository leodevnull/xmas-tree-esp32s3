#include "scenes.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "gfx.h"

// У двоколірних SSD1306 верхні 16 рядків жовті, решта сині.
// Тому зірка й заголовки живуть у верхній смузі, а малюнок нижче.

// ==================== Сніг ====================
#define FLAKES 26
static struct { float x, y, speed; } s_flake[FLAKES];

static void snow(int frame)
{
    for (int i = 0; i < FLAKES; i++) {
        s_flake[i].y += s_flake[i].speed;
        if (s_flake[i].y >= SCR_H) {
            s_flake[i].y = 0;
            s_flake[i].x = rand() % SCR_W;
        }
        int x = s_flake[i].x + 2.0f * sinf(frame * 0.05f + i);
        int y = s_flake[i].y;
        gfx_pixel(x, y, true);
        if (i % 4 == 0) gfx_pixel(x + 1, y, true);  // кілька більших сніжинок
    }
}

void scenes_init(void)
{
    for (int i = 0; i < FLAKES; i++) {
        s_flake[i].x = rand() % SCR_W;
        s_flake[i].y = rand() % SCR_H;
        s_flake[i].speed = 0.3f + (rand() % 70) / 100.0f;
    }
}

// ==================== Ялинка ====================
#define TREE_X 32

static void star(int cx, int cy, bool big)
{
    static const uint8_t shape[7] = {0x08, 0x08, 0x7F, 0x3E, 0x1C, 0x36, 0x22};
    for (int r = 0; r < 7; r++)
        for (int c = 0; c < 7; c++)
            if (shape[r] & (0x40 >> c)) gfx_pixel(cx - 3 + c, cy - 3 + r, true);
    if (big) {  // промені
        gfx_pixel(cx - 6, cy - 1, true);
        gfx_pixel(cx + 6, cy - 1, true);
        gfx_pixel(cx - 5, cy - 5, true);
        gfx_pixel(cx + 5, cy - 5, true);
    }
}

static void tree(int frame)
{
    // Три яруси гілок: {верх, низ, півширина зверху, півширина знизу}
    static const int tier[3][4] = {{16, 28, 1, 11}, {26, 41, 5, 18}, {38, 55, 9, 25}};
    for (int t = 0; t < 3; t++) {
        int y0 = tier[t][0], y1 = tier[t][1];
        for (int y = y0; y <= y1; y++) {
            int hw = tier[t][2] + (tier[t][3] - tier[t][2]) * (y - y0) / (y1 - y0);
            gfx_hline(TREE_X - hw, TREE_X + hw, y, false);  // щоб крізь ялинку не було видно сніг
            gfx_pixel(TREE_X - hw, y, true);
            gfx_pixel(TREE_X + hw, y, true);
            // рідка «хвоя»
            for (int x = TREE_X - hw + 2; x < TREE_X + hw - 1; x++)
                if ((x + y * 3) % 7 == 0 && y % 2 == 0) gfx_pixel(x, y, true);
        }
        gfx_hline(TREE_X - tier[t][3], TREE_X + tier[t][3], y1, true);
        // нижній ярус перекриває лінію попереднього, лишаються тільки краї
    }
    gfx_rect(TREE_X - 3, 56, 7, 6, true);  // стовбур

    // Кульки: по черзі світяться повністю або лише контуром
    static const int ball[][2] = {{32, 22}, {27, 33}, {37, 35}, {21, 48}, {32, 46}, {43, 49}};
    for (unsigned i = 0; i < sizeof(ball) / sizeof(ball[0]); i++) {
        int x = ball[i][0], y = ball[i][1];
        bool lit = ((frame / 12) + i) % 3 != 0;
        gfx_rect(x - 2, y - 2, 5, 5, false);
        gfx_rect(x - 1, y - 2, 3, 5, true);
        gfx_rect(x - 2, y - 1, 5, 3, true);
        if (!lit) gfx_rect(x - 1, y - 1, 3, 3, false);
    }
    star(TREE_X, 10, (frame / 10) % 2);
}

void scene_tree(int frame, const moment_t *m)
{
    char t[24];
    gfx_clear();
    snow(frame);
    gfx_hline(0, SCR_W - 1, 62, true);  // сніговий покрив
    gfx_hline(0, SCR_W - 1, 63, true);
    tree(frame);

    // Перші два тижні січня вже вітаємо з роком, що настав
    bool greeting = m->now.tm_mon == 0 && m->now.tm_mday <= 14;
    int year = greeting ? m->next_year - 1 : m->next_year;

    const int cx = 94;
    snprintf(t, sizeof(t), "%02d:%02d", m->now.tm_hour, m->now.tm_min);
    gfx_rect(cx - 17, 2, 34, 12, false);
    gfx_text_center(cx, 3, t);
    gfx_rect(cx - 32, 18, 64, 43, false);
    gfx_text_center(cx, 18, greeting ? "З Новим" : "Скоро");
    snprintf(t, sizeof(t), "%d", year);
    gfx_big(cx - 20, 28, t);
    gfx_text_center(cx, 49, greeting ? "роком!" : "рік!");
}

// ==================== Відлік ====================
static const char *days_word(long d)
{
    if (d % 100 >= 11 && d % 100 <= 14) return "днів";
    if (d % 10 == 1) return "день";
    if (d % 10 >= 2 && d % 10 <= 4) return "дні";
    return "днів";
}

void scene_countdown(int frame, const moment_t *m)
{
    char t[24];
    gfx_clear();

    if (m->left_s <= 10 && m->left_s > 0) {  // фінальні секунди на весь екран
        gfx_huge(64, 2, (int)m->left_s, 3);
        return;
    }

    snow(frame);
    long d = m->left_s / 86400;
    int  h = m->left_s / 3600 % 24, min = m->left_s / 60 % 60, s = m->left_s % 60;

    gfx_rect(8, 0, 112, 13, false);
    snprintf(t, sizeof(t), "До %d року %s", m->next_year, m->exact ? "" : "~");
    gfx_text_center(64, 2, t);

    gfx_rect(20, 17, 88, 46, false);
    if (d > 0) {
        snprintf(t, sizeof(t), "%ld", d);
        int digits = 0;
        while (t[digits]) digits++;
        int w = digits * 10 + 4 + gfx_text_width(days_word(d));
        gfx_big(64 - w / 2, 17, t);
        gfx_text(64 - w / 2 + digits * 10 + 4, 24, days_word(d));
        snprintf(t, sizeof(t), "%02d:%02d:%02d", h, min, s);
        gfx_big(24, 41, t);
    } else {
        snprintf(t, sizeof(t), "%02d:%02d:%02d", h, min, s);
        gfx_big(24, 24, t);
        gfx_text_center(64, 48, "Уже сьогодні!");
    }
}

// ==================== Передбачення ====================
// До 3 рядків по 20 символів. Додавайте свої!
static const char *const FORTUNE[][3] = {
    {"Код збереться", "з першого разу", ""},
    {"Рік буде щедрим", "на добрі новини", ""},
    {"Знайдеться те,", "що давно шукали", ""},
    {"Чекає подорож,", "про яку мріяли", ""},
    {"Удача вже в дорозі", "Зустрічайте чаєм", ""},
    {"Новий друг", "з'явиться там,", "де не чекали"},
    {"Паяльник гріється", "не дарма: проєкт", "вдасться!"},
    {"Мандаринів буде", "більше, ніж справ", ""},
    {"Сміливе рішення", "окупиться навесні", ""},
    {"Час на себе", "нарешті", "знайдеться"},
    {"Хтось скаже саме", "ті слова, які", "потрібні"},
    {"Мрія здійсниться,", "якщо почати", "в січні"},
    {"Рік навчить", "чогось дуже", "цікавого"},
    {"Вдома буде тепло", "і затишно", ""},
    {"Танк поїде сам", "і навіть туди,", "куди треба"},
    {"Спитайте ще раз", "після шматочка", "торта"},
};
#define FORTUNES ((int)(sizeof(FORTUNE) / sizeof(FORTUNE[0])))
static int s_fortune = -1;
static int s_fortune_start = -1;

int scene_fortunes_count(void) { return FORTUNES; }
const char *scene_fortune_line(int n, int line) { return FORTUNE[n][line]; }

void scene_new_fortune(void)
{
    int n;
    do n = rand() % FORTUNES; while (n == s_fortune);  // двічі поспіль те саме не випаде
    s_fortune = n;
    s_fortune_start = -1;
}

static void gift(int cx, int y, int lid)
{
    gfx_frame(cx - 14, y + 8, 29, 22);
    gfx_rect(cx - 2, y + 8, 5, 22, true);
    gfx_rect(cx - 17, y + 2 - lid, 35, 6, false);
    gfx_frame(cx - 17, y + 2 - lid, 35, 6);
    gfx_rect(cx - 2, y + 2 - lid, 5, 6, true);
    gfx_frame(cx - 9, y - 3 - lid, 8, 6);
    gfx_frame(cx + 2, y - 3 - lid, 8, 6);
}

void scene_fortune(int frame)
{
    if (s_fortune < 0) scene_new_fortune();
    if (s_fortune_start < 0) s_fortune_start = frame;
    int t = frame - s_fortune_start;

    gfx_clear();
    gfx_text_center(64, 2, "Передбачення");
    if (t < 30) {  // коробка труситься, потім відкривається
        int shake = t < 20 ? ((t / 2) % 2 ? 2 : -2) : 0;
        gift(64 + shake, 28, t < 20 ? 0 : (t - 20) / 2);
        return;
    }
    int lines = FORTUNE[s_fortune][2][0] ? 3 : 2;
    int y = 16 + (48 - lines * 14) / 2 + 1;
    for (int i = 0; i < lines; i++) gfx_text_center(64, y + i * 14, FORTUNE[s_fortune][i]);
}

// ==================== Феєрверк ====================
#define SPARKS 72
static struct { float x, y, vx, vy; int life; } s_spark[SPARKS];

void scene_fireworks(int frame, int year)
{
    if (frame % 14 == 0) {  // новий залп займає третину іскор
        int first = (frame / 14 % 3) * (SPARKS / 3);
        float cx = 12 + rand() % 104, cy = 12 + rand() % 36;
        for (int i = 0; i < SPARKS / 3; i++) {
            float a = i * 6.2832f / (SPARKS / 3), v = (i % 2 ? 1.6f : 0.9f);
            s_spark[first + i].x = cx;
            s_spark[first + i].y = cy;
            s_spark[first + i].vx = v * cosf(a);
            s_spark[first + i].vy = v * sinf(a);
            s_spark[first + i].life = 22 + rand() % 14;
        }
    }
    gfx_clear();
    for (int i = 0; i < SPARKS; i++) {
        if (s_spark[i].life <= 0) continue;
        s_spark[i].life--;
        s_spark[i].x += s_spark[i].vx;
        s_spark[i].y += s_spark[i].vy;
        s_spark[i].vy += 0.03f;  // тяжіння
        gfx_pixel(s_spark[i].x, s_spark[i].y, true);
        if (s_spark[i].life > 14) gfx_pixel(s_spark[i].x + 1, s_spark[i].y, true);
    }
    gfx_rect(28, 17, 72, 46, false);
    gfx_text_center(64, 18, "З Новим");
    char t[12];
    snprintf(t, sizeof(t), "%d", year);
    gfx_big(44, 29, t);
    gfx_text_center(64, 51, "роком!");
}

void scene_toast(const char *text)
{
    int w = gfx_text_width(text) + 8;
    gfx_rect(64 - w / 2 - 1, 49, w + 2, 15, false);
    gfx_frame(64 - w / 2, 50, w, 14);
    gfx_text_center(64, 52, text);
}
