/*
 * m5ioe1.h - IO エキスパンダ「M5IOE1」の最小限のドライバです。
 *
 * CoreMatrix では、LED マトリクス・TF カード・Grove・ブザーの電源を
 * M5IOE1 の端子で ON/OFF しています。LED マトリクスの電源（M5IOE1 の GPIO4）を
 * ON にしないと、TM1680 に正しくデータを送っても LED は光りません。
 *
 * レジスタ情報は M5Stack 公式ライブラリ M5Unified / M5GFX（MIT ライセンス）の
 * M5IOE1_Class と CoreMatrix の電源投入手順を参考にしています。
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* M5IOE1 の I2C アドレスです。 */
#define M5IOE1_I2C_ADDR  0x4F

/* M5IOE1 の端子番号です（データシート上の「GPIO1〜14」を 0 始まりにしたものです）。 */
#define M5IOE1_PIN_LED_MATRIX_POWER  3   /* GPIO4 : LED マトリクスの電源 */

/* M5IOE1 を初期化します。 */
esp_err_t m5ioe1_init(void);

/* 指定した端子をプッシュプル出力にして、HIGH / LOW を出力します。 */
esp_err_t m5ioe1_write_output(uint8_t pin, bool high);

/* LED マトリクスの電源を ON にします（安定するまで少し待ちます）。 */
esp_err_t m5ioe1_power_on_led_matrix(void);

#ifdef __cplusplus
}
#endif
