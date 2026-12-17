/*
 * bmi270.h - 6 軸 IMU「BMI270」の最小限のドライバです（加速度のみ使います）。
 *
 * BMI270 は起動のたびに、Bosch が配布している約 8KB の設定ファイルを
 * センサーへ書き込む必要があります（bmi270_config.c に入っています）。
 * 手順は Bosch のデータシートと公式 SensorAPI、M5Unified の BMI270_Class を
 * 参考にしています。
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* BMI270 の I2C アドレスです。 */
#define BMI270_I2C_ADDR  0x68

/* Bosch 公式の設定ファイルです（bmi270_config.c で定義しています）。 */
extern const uint8_t bmi270_config_file[];
extern const size_t bmi270_config_file_size;

/* BMI270 を初期化し、加速度センサーを 100Hz・±8G で動かします。 */
esp_err_t bmi270_init(void);

/*
 * 新しい加速度データがあれば読み出します。
 *   戻り値      : 新しいデータを読めたら true、まだ無ければ false です。
 *   ax, ay, az : 加速度（単位は G）です。
 * 軸の向きはセンサー本来のもの（基板の向きに合わせる前）です。
 */
bool bmi270_read_accel(float *ax, float *ay, float *az);

#ifdef __cplusplus
}
#endif
