/*
 * buttons.c - A/B/C ボタンの「押した瞬間」を検出する処理です。
 */
#include "buttons.h"

#include "m5pm1.h"

/* 前回読み取った生の状態です。 */
static uint8_t s_last_raw = 0;
/* チャタリングを取り除いたあとの、確定した状態です。 */
static uint8_t s_stable = 0;

uint8_t buttons_poll(void)
{
    uint8_t raw = 0;
    if (m5pm1_read_buttons(&raw) != ESP_OK) {
        return 0;  /* 読み取りに失敗したときは「何も押されていない」として扱います。 */
    }

    /* 前回と今回で同じ値だったビットだけを、確定した状態に反映します。 */
    const uint8_t same = (uint8_t)~(raw ^ s_last_raw);
    const uint8_t new_stable = (uint8_t)((s_stable & ~same) | (raw & same));
    s_last_raw = raw;

    /* 「前は押されていなかった → 今は押されている」ビットが、押した瞬間です。 */
    const uint8_t pressed_now = (uint8_t)(new_stable & ~s_stable);
    s_stable = new_stable;
    return pressed_now;
}

uint8_t buttons_held(void)
{
    return s_stable;
}
