/*
 * tm1680.h - 16x16 LED マトリクスドライバ「TM1680」のドライバです。
 *
 * TM1680 は I2C でコマンドと表示データを受け取ります。
 * 読み出しには応答しないため、書き込みだけで制御します。
 *
 * 表示データの並び方は M5Stack 公式ライブラリ M5GFX（Panel_TM1680）を
 * 参考にしています。
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* TM1680 の I2C アドレスです。 */
#define TM1680_I2C_ADDR  0x72

/* LED マトリクスの大きさです。 */
#define TM1680_WIDTH   16
#define TM1680_HEIGHT  16

/* 明るさの段階数です（0〜15 の 16 段階です）。 */
#define TM1680_BRIGHTNESS_MAX 15

/* TM1680 を初期化し、LED を点灯できる状態にします。 */
esp_err_t tm1680_init(void);

/*
 * 明るさを設定します。
 *   level : 0（いちばん暗い）〜 15（いちばん明るい）
 */
esp_err_t tm1680_set_brightness(uint8_t level);

/*
 * 16x16 の画像を LED に表示します。
 *   pixels[y][x] が 0 以外なら、その LED を点灯します。
 */
esp_err_t tm1680_show(const uint8_t pixels[TM1680_HEIGHT][TM1680_WIDTH]);

#ifdef __cplusplus
}
#endif
