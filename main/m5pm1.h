/*
 * m5pm1.h - 電源 IC「M5PM1」の最小限のドライバです。
 *
 * CoreMatrix の A/B/C ボタンは ESP32-C61 には直接つながっておらず、
 * M5PM1 の GPIO0/1/2 につながっています（押すと LOW になります）。
 * そのため、ボタンの状態は I2C で M5PM1 のレジスタを読んで調べます。
 *
 * レジスタ情報は M5Stack 公式ライブラリ M5Unified（MIT ライセンス）の
 * M5PM1_Class を参考にしています。
 */
#pragma once

#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* M5PM1 の I2C アドレスです。 */
#define M5PM1_I2C_ADDR  0x6E

/* M5PM1 を初期化し、ボタン用の GPIO0〜2 を入力に設定します。 */
esp_err_t m5pm1_init(void);

/*
 * ボタンの「押されている」状態をビットで返します。
 *   bit0 = A ボタン, bit1 = B ボタン, bit2 = C ボタン（1 = 押されている）
 */
esp_err_t m5pm1_read_buttons(uint8_t *pressed_bits);

#ifdef __cplusplus
}
#endif
