/*
 * life.c - ライフゲーム本体（盤面と世代計算）です。
 */
#include "life.h"

#include <string.h>

#include "app_config.h"
#include "esp_random.h"
#include "patterns.h"

/* 現在の盤面です。 */
uint8_t life_grid[LIFE_HEIGHT][LIFE_WIDTH];

/* 次の世代の計算や、振る前の盤面の保存に使う作業領域です。 */
static uint8_t s_work[LIFE_HEIGHT][LIFE_WIDTH];

/* 0〜99 の乱数を返します。ESP32 のハードウェア乱数を使っています。 */
static uint32_t random_percent(void)
{
    return esp_random() % 100;
}

/* 座標を盤面の範囲に折り返します（トーラス処理）。例：-1 → 15、16 → 0 */
static int wrap_x(int x)
{
    return (x + LIFE_WIDTH) % LIFE_WIDTH;
}
static int wrap_y(int y)
{
    return (y + LIFE_HEIGHT) % LIFE_HEIGHT;
}

int life_pattern_total(void)
{
    return PATTERN_COUNT + 1;  /* 最後の 1 つはランダム配置です。 */
}

const char *life_load_pattern(int index)
{
    if (index >= 0 && index < PATTERN_COUNT) {
        /* 文字で描かれたパターンを、1 文字ずつセルに変換します。 */
        const life_pattern_t *pattern = &k_patterns[index];
        for (int y = 0; y < LIFE_HEIGHT; ++y) {
            for (int x = 0; x < LIFE_WIDTH; ++x) {
                life_grid[y][x] = (pattern->rows[y][x] == 'O') ? 1 : 0;
            }
        }
        return pattern->name;
    }

    /* ランダム配置です。各セルを RANDOM_FILL_PERCENT % の確率で生かします。 */
    for (int y = 0; y < LIFE_HEIGHT; ++y) {
        for (int x = 0; x < LIFE_WIDTH; ++x) {
            life_grid[y][x] = (random_percent() < RANDOM_FILL_PERCENT) ? 1 : 0;
        }
    }
    return "Random";
}

/* (x, y) のまわり 8 マスにいる生きたセルの数を数えます（端は反対側とつながっています）。 */
static int count_neighbors(int x, int y)
{
    int count = 0;
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0) {
                continue;  /* 自分自身は数えません。 */
            }
            count += life_grid[wrap_y(y + dy)][wrap_x(x + dx)];
        }
    }
    return count;
}

void life_step(void)
{
    /* 次の世代を作業領域に計算します。 */
    for (int y = 0; y < LIFE_HEIGHT; ++y) {
        for (int x = 0; x < LIFE_WIDTH; ++x) {
            const int n = count_neighbors(x, y);
            if (life_grid[y][x]) {
                s_work[y][x] = (n == 2 || n == 3) ? 1 : 0;   /* 生存の条件です。 */
            } else {
                s_work[y][x] = (n == 3) ? 1 : 0;             /* 誕生の条件です。 */
            }
        }
    }
    /* 計算し終えた次の世代を、現在の盤面に写します。 */
    memcpy(life_grid, s_work, sizeof(life_grid));
}

int life_count_alive(void)
{
    int count = 0;
    for (int y = 0; y < LIFE_HEIGHT; ++y) {
        for (int x = 0; x < LIFE_WIDTH; ++x) {
            count += life_grid[y][x];
        }
    }
    return count;
}

int life_spawn_toward(shake_dir_t dir, uint32_t spawn_percent)
{
    /* 振った方向を、となりのセルへのずれ（dx, dy）に直します。 */
    int dx = 0;
    int dy = 0;
    switch (dir) {
    case SHAKE_UP:    dy = -1; break;
    case SHAKE_DOWN:  dy =  1; break;
    case SHAKE_LEFT:  dx = -1; break;
    case SHAKE_RIGHT: dx =  1; break;
    default:          return 0;
    }

    /*
     * 振る前の盤面を作業領域に保存しておき、判定にはそちらを使います。
     * こうすることで、生まれたばかりのセルが連鎖してさらにセルを生むことを防ぎます。
     */
    memcpy(s_work, life_grid, sizeof(life_grid));

    int spawned = 0;
    for (int y = 0; y < LIFE_HEIGHT; ++y) {
        for (int x = 0; x < LIFE_WIDTH; ++x) {
            if (!s_work[y][x]) {
                continue;  /* 振る前に死んでいたセルからは生まれません。 */
            }
            const int tx = wrap_x(x + dx);
            const int ty = wrap_y(y + dy);
            if (life_grid[ty][tx]) {
                continue;  /* すでに生きているセルには重ねません。 */
            }
            if (random_percent() < spawn_percent) {
                life_grid[ty][tx] = 1;
                ++spawned;
            }
        }
    }
    return spawned;
}
