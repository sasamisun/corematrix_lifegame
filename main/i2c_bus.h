/*
 * i2c_bus.h - 本体内部の I2C バスを扱う小さな共通処理です。
 *
 * CoreMatrix の内部 I2C（SDA=GPIO0, SCL=GPIO1）には、次の 4 つのデバイスが
 * つながっています。
 *   0x6E : M5PM1   … 電源 IC（ボタン A/B/C もここにつながっています）
 *   0x4F : M5IOE1  … IO エキスパンダ（LED マトリクスなどの電源スイッチ）
 *   0x72 : TM1680  … 16x16 LED マトリクスのドライバ
 *   0x68 : BMI270  … 6 軸 IMU（加速度・ジャイロ）
 * Grove ポートも同じバスを共有しているので、外付けデバイスを足すときは
 * アドレスの重複に気をつけてください。
 */
#pragma once

#include <stdint.h>
#include <stddef.h>

#include "esp_err.h"
#include "driver/i2c_master.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 内部 I2C のピン番号です。 */
#define I2C_BUS_SDA_GPIO  0
#define I2C_BUS_SCL_GPIO  1

/* I2C バスを初期化します。最初に 1 回だけ呼んでください。 */
esp_err_t i2c_bus_init(void);

/*
 * バスにデバイスを登録し、通信用のハンドルを受け取ります。
 *   addr     : 7 ビットの I2C アドレスです。
 *   speed_hz : そのデバイスとの通信速度（Hz）です。
 */
esp_err_t i2c_bus_add_device(uint8_t addr, uint32_t speed_hz, i2c_master_dev_handle_t *out_handle);

/* 生のバイト列をそのまま送信します（TM1680 のコマンド送信などに使います）。 */
esp_err_t i2c_bus_write_raw(i2c_master_dev_handle_t dev, const uint8_t *data, size_t len);

/* レジスタ reg から len バイトを読み出します。 */
esp_err_t i2c_bus_read_reg(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t *data, size_t len);

/* レジスタ reg から len バイトを書き込みます（最大 256 バイトまでです）。 */
esp_err_t i2c_bus_write_reg(i2c_master_dev_handle_t dev, uint8_t reg, const uint8_t *data, size_t len);

/* 1 バイトのレジスタを書き込みます。 */
esp_err_t i2c_bus_write_reg8(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t value);

/* 1 バイトのレジスタを読み出します。 */
esp_err_t i2c_bus_read_reg8(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t *value);

/*
 * 1 バイトのレジスタの一部のビットだけを書き換えます。
 * （読み出し → mask のビットを value に置き換え → 書き込み、の順に行います。）
 */
esp_err_t i2c_bus_update_bits(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t mask, uint8_t value);

#ifdef __cplusplus
}
#endif
