/*
 * bmi270.c - 6 軸 IMU「BMI270」の最小限のドライバです（加速度のみ使います）。
 *
 * 【初期化の手順（Bosch データシートより）】
 *   1. チップ ID（0x24）を確認します。
 *   2. ソフトリセットし、2ms 以上待ちます。
 *   3. 省電力モードを解除します（PWR_CONF = 0x00）。
 *   4. INIT_CTRL = 0x00 にしてから、設定ファイルを INIT_DATA へ書き込みます。
 *   5. INIT_CTRL = 0x01 にし、INTERNAL_STATUS が「初期化完了（0x01）」になるまで待ちます。
 *   6. 加速度センサーを有効にし、測定の速さと範囲を設定します。
 */
#include "bmi270.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "i2c_bus.h"

static const char *TAG = "bmi270";

/* ---- レジスタ番号です ---- */
#define REG_CHIP_ID          0x00
#define REG_STATUS           0x03  /* bit7 : 新しい加速度データあり */
#define REG_ACC_X_LSB        0x0C  /* 加速度 X/Y/Z（各 2 バイト、リトルエンディアン） */
#define REG_INTERNAL_STATUS  0x21  /* 下位 4 ビットが 0x01 なら初期化完了です */
#define REG_ACC_CONF         0x40  /* 加速度の測定の速さ・フィルタ */
#define REG_ACC_RANGE        0x41  /* 加速度の測定範囲 */
#define REG_INIT_CTRL        0x59
#define REG_INIT_ADDR_0      0x5B  /* 設定ファイルの書き込み位置（2 バイト） */
#define REG_INIT_DATA        0x5E  /* 設定ファイルの書き込み先 */
#define REG_PWR_CONF         0x7C
#define REG_PWR_CTRL         0x7D
#define REG_CMD              0x7E

#define BMI270_CHIP_ID       0x24
#define CMD_SOFT_RESET       0xB6

/* 設定値です。 */
#define ACC_CONF_100HZ_NORMAL 0xA8  /* ODR 100Hz / 標準フィルタ / 高性能モード */
#define ACC_RANGE_8G          0x02  /* ±8G */
#define PWR_CTRL_ACC_EN       0x04  /* 加速度センサーを有効にします */
#define PWR_CONF_NORMAL       0x02  /* 省電力を使わず、FIFO の自動復帰だけ有効にします */

/* ±8G を 16 ビットで表すので、1 カウントあたりの G です。 */
#define ACC_SCALE_8G (8.0f / 32768.0f)

/* 設定ファイルを何バイトずつ書き込むかです（偶数である必要があります）。 */
#define CONFIG_CHUNK_SIZE 128

/* BMI270 とは 400kHz で通信します。 */
#define BMI270_I2C_SPEED_HZ 400000

/*
 * 起動待ちの設定です。
 * 電源 ON 直後に応答が遅れることがあるので、最大 200ms まで 10ms おきにチップ ID を確認します。
 */
#define BMI270_STARTUP_WAIT_MAX_MS 200
#define BMI270_STARTUP_POLL_MS     10

static i2c_master_dev_handle_t s_dev = NULL;

/* 設定ファイルを少しずつ BMI270 に書き込みます。 */
static esp_err_t upload_config_file(void)
{
    for (size_t index = 0; index < bmi270_config_file_size; index += CONFIG_CHUNK_SIZE) {
        size_t len = bmi270_config_file_size - index;
        if (len > CONFIG_CHUNK_SIZE) {
            len = CONFIG_CHUNK_SIZE;
        }
        /* 書き込み位置は「ワード（2 バイト）単位」で、下位 4 ビットと上位 8 ビットに分けて指定します。 */
        const uint8_t addr[2] = {
            (uint8_t)((index / 2) & 0x0F),
            (uint8_t)((index / 2) >> 4),
        };
        esp_err_t err = i2c_bus_write_reg(s_dev, REG_INIT_ADDR_0, addr, sizeof(addr));
        if (err == ESP_OK) {
            err = i2c_bus_write_reg(s_dev, REG_INIT_DATA, &bmi270_config_file[index], len);
        }
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "設定ファイルの書き込みに失敗しました（位置 %u）", (unsigned)index);
            return err;
        }
    }
    return ESP_OK;
}

esp_err_t bmi270_init(void)
{
    esp_err_t err = i2c_bus_add_device(BMI270_I2C_ADDR, BMI270_I2C_SPEED_HZ, &s_dev);
    if (err != ESP_OK) {
        return err;
    }

    /*
     * 1. チップ ID を確認します。
     *    電源 ON 直後は応答が遅れることがあるので、正しい ID が読めるまで少し待ちながら繰り返します。
     */
    uint8_t chip_id = 0;
    int waited_ms = 0;
    while (true) {
        err = i2c_bus_read_reg8(s_dev, REG_CHIP_ID, &chip_id);
        if ((err == ESP_OK && chip_id == BMI270_CHIP_ID) || waited_ms >= BMI270_STARTUP_WAIT_MAX_MS) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(BMI270_STARTUP_POLL_MS));
        waited_ms += BMI270_STARTUP_POLL_MS;
    }
    if (err != ESP_OK || chip_id != BMI270_CHIP_ID) {
        ESP_LOGE(TAG, "BMI270 が見つかりません（ID: 0x%02X）", chip_id);
        return (err != ESP_OK) ? err : ESP_ERR_NOT_FOUND;
    }

    /* 2. ソフトリセットします。 */
    i2c_bus_write_reg8(s_dev, REG_CMD, CMD_SOFT_RESET);
    vTaskDelay(pdMS_TO_TICKS(5));

    /* 3. 省電力モードを解除します（解除後、450us 以上待つ必要があります）。 */
    i2c_bus_write_reg8(s_dev, REG_PWR_CONF, 0x00);
    vTaskDelay(pdMS_TO_TICKS(2));

    /* 4. 設定ファイルを書き込みます。 */
    i2c_bus_write_reg8(s_dev, REG_INIT_CTRL, 0x00);
    err = upload_config_file();
    if (err != ESP_OK) {
        return err;
    }

    /* 5. 書き込み完了を知らせ、初期化が終わるまで待ちます（最大 20ms 程度かかります）。 */
    i2c_bus_write_reg8(s_dev, REG_INIT_CTRL, 0x01);
    uint8_t status = 0;
    for (int retry = 0; retry < 20; ++retry) {
        vTaskDelay(pdMS_TO_TICKS(5));
        if (i2c_bus_read_reg8(s_dev, REG_INTERNAL_STATUS, &status) == ESP_OK
            && (status & 0x0F) == 0x01) {
            break;
        }
    }
    if ((status & 0x0F) != 0x01) {
        ESP_LOGE(TAG, "BMI270 の初期化が完了しませんでした（状態: 0x%02X）", status);
        return ESP_FAIL;
    }

    /* 6. 加速度センサーを有効にし、100Hz・±8G で測定します。 */
    i2c_bus_write_reg8(s_dev, REG_PWR_CTRL, PWR_CTRL_ACC_EN);
    i2c_bus_write_reg8(s_dev, REG_ACC_CONF, ACC_CONF_100HZ_NORMAL);
    i2c_bus_write_reg8(s_dev, REG_ACC_RANGE, ACC_RANGE_8G);
    i2c_bus_write_reg8(s_dev, REG_PWR_CONF, PWR_CONF_NORMAL);

    ESP_LOGI(TAG, "BMI270 を初期化しました");
    return ESP_OK;
}

bool bmi270_read_accel(float *ax, float *ay, float *az)
{
    if (s_dev == NULL) {
        return false;
    }

    /* 新しいデータがあるかどうかを確認します。 */
    uint8_t status = 0;
    if (i2c_bus_read_reg8(s_dev, REG_STATUS, &status) != ESP_OK || !(status & 0x80)) {
        return false;
    }

    /* X/Y/Z の 6 バイトをまとめて読み出します。 */
    uint8_t raw[6];
    if (i2c_bus_read_reg(s_dev, REG_ACC_X_LSB, raw, sizeof(raw)) != ESP_OK) {
        return false;
    }
    const int16_t x = (int16_t)((raw[1] << 8) | raw[0]);
    const int16_t y = (int16_t)((raw[3] << 8) | raw[2]);
    const int16_t z = (int16_t)((raw[5] << 8) | raw[4]);

    *ax = x * ACC_SCALE_8G;
    *ay = y * ACC_SCALE_8G;
    *az = z * ACC_SCALE_8G;
    return true;
}
