/*
 * m5ioe1.c - IO エキスパンダ「M5IOE1」の最小限のドライバです。
 *
 * M5IOE1 のレジスタは、14 本の端子を「下位バイト（端子 0〜7）」と
 * 「上位バイト（端子 8〜13）」の 2 バイトに分けて持っています。
 * 端子 n のビットは「レジスタ番号 + (n / 8)」の「1 << (n % 8)」です。
 */
#include "m5ioe1.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "i2c_bus.h"

static const char *TAG = "m5ioe1";

/* ---- レジスタ番号です（M5Unified の M5IOE1_Class より） ---- */
#define REG_UID_L        0x00  /* 固有 ID */
#define REG_GPIO_MODE_L  0x03  /* 端子の向き（1 = 出力） */
#define REG_GPIO_OUT_L   0x05  /* 出力レベル */
#define REG_GPIO_DRV_L   0x13  /* 出力方式（0 = プッシュプル, 1 = オープンドレイン） */
#define REG_I2C_CFG      0x23  /* I2C 設定（0 でアイドル時のスリープを無効化） */

/* 端子の数です。 */
#define M5IOE1_PIN_COUNT 14

/* M5IOE1 は 100kHz で通信します。 */
#define M5IOE1_I2C_SPEED_HZ 100000

/*
 * 起動待ちの設定です。
 * 電源 ON 直後は M5IOE1 の中のマイコンがまだ起動中で、I2C に応答しないことがあります。
 * そのため、最大 1000ms まで 10ms おきに応答を確認します。
 */
#define M5IOE1_STARTUP_WAIT_MAX_MS 1000
#define M5IOE1_STARTUP_POLL_MS     10

static i2c_master_dev_handle_t s_dev = NULL;

/* 端子 pin に対応するレジスタ番号を返します。 */
static uint8_t reg_for_pin(uint8_t reg_low, uint8_t pin)
{
    return (uint8_t)(reg_low + (pin >> 3));
}

/* 端子 pin に対応するビットを返します。 */
static uint8_t bit_for_pin(uint8_t pin)
{
    return (uint8_t)(1u << (pin & 7));
}

esp_err_t m5ioe1_init(void)
{
    esp_err_t err = i2c_bus_add_device(M5IOE1_I2C_ADDR, M5IOE1_I2C_SPEED_HZ, &s_dev);
    if (err != ESP_OK) {
        return err;
    }

    /*
     * 固有 ID を読んで、M5IOE1 が応答するか確認します。
     * 電源 ON 直後は M5IOE1 の中のマイコンがまだ起動中で応答しないことがあるので、
     * 読めるまで少しずつ待ちながら繰り返します。
     */
    uint8_t uid[2] = {0};
    int waited_ms = 0;
    while (true) {
        err = i2c_bus_read_reg(s_dev, REG_UID_L, uid, sizeof(uid));
        if (err == ESP_OK || waited_ms >= M5IOE1_STARTUP_WAIT_MAX_MS) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(M5IOE1_STARTUP_POLL_MS));
        waited_ms += M5IOE1_STARTUP_POLL_MS;
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "M5IOE1 が応答しません（%d ms 待ちました）: %s", waited_ms, esp_err_to_name(err));
        return err;
    }
    ESP_LOGI(TAG, "M5IOE1 の応答を確認しました（%d ms 待ちました）", waited_ms);

    /* アイドル時の I2C スリープを止め、常に応答するようにします。 */
    err = i2c_bus_write_reg8(s_dev, REG_I2C_CFG, 0x00);
    ESP_LOGI(TAG, "M5IOE1 を初期化しました（UID: 0x%02X%02X）", uid[1], uid[0]);
    return err;
}

esp_err_t m5ioe1_write_output(uint8_t pin, bool high)
{
    if (pin >= M5IOE1_PIN_COUNT) {
        return ESP_ERR_INVALID_ARG;
    }
    const uint8_t bit = bit_for_pin(pin);

    /* 1. 出力方式をプッシュプルにします（DRV のビットを 0 にします）。 */
    esp_err_t err = i2c_bus_update_bits(s_dev, reg_for_pin(REG_GPIO_DRV_L, pin), bit, 0x00);
    /* 2. 端子を出力にします（MODE のビットを 1 にします）。 */
    if (err == ESP_OK) {
        err = i2c_bus_update_bits(s_dev, reg_for_pin(REG_GPIO_MODE_L, pin), bit, bit);
    }
    /* 3. 出力レベルを設定します。 */
    if (err == ESP_OK) {
        err = i2c_bus_update_bits(s_dev, reg_for_pin(REG_GPIO_OUT_L, pin), bit, high ? bit : 0x00);
    }
    return err;
}

esp_err_t m5ioe1_power_on_led_matrix(void)
{
    esp_err_t err = m5ioe1_write_output(M5IOE1_PIN_LED_MATRIX_POWER, true);
    /* 電源が安定するまで 20ms 待ちます（M5GFX の電源投入手順と同じ待ち時間です）。 */
    vTaskDelay(pdMS_TO_TICKS(20));
    return err;
}
