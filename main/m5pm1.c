/*
 * m5pm1.c - 電源 IC「M5PM1」の最小限のドライバです。
 *
 * このプログラムで使うのは「ボタンの読み取り」だけなので、
 * 充電やスリープなどの機能は実装していません。
 */
#include "m5pm1.h"

#include <stdbool.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "i2c_bus.h"

static const char *TAG = "m5pm1";

/* ---- レジスタ番号です（M5Unified の M5PM1_Class より） ---- */
#define REG_DEVICE_ID   0x00  /* デバイス ID（2 バイト, 0x2050） */
#define REG_I2C_CFG     0x09  /* I2C 設定（0 でアイドル時のスリープを無効化） */
#define REG_WDT_CNT     0x0A  /* ウォッチドッグ（0 で無効化） */
#define REG_GPIO_MODE   0x10  /* GPIO の向き（ビットが 1 で出力、0 で入力） */
#define REG_GPIO_IN     0x12  /* GPIO の入力レベル */
#define REG_GPIO_FUNC0  0x16  /* GPIO0〜3 の機能選択（1 ピンあたり 2 ビット、00 = 普通の GPIO） */

/* M5PM1 のデバイス ID です。 */
#define M5PM1_DEVICE_ID 0x2050

/* ボタンがつながっている GPIO0〜2 のビットマスクです。 */
#define BUTTON_BITS     0x07

/* M5PM1 は 100kHz で通信します。 */
#define M5PM1_I2C_SPEED_HZ 100000

/*
 * 起動待ちの設定です。
 * 電源 ON 直後は M5PM1 の中のマイコンがまだ起動中で、I2C に応答しないことがあります。
 * そのため、最大 1000ms まで 10ms おきに応答を確認します。
 */
#define M5PM1_STARTUP_WAIT_MAX_MS 1000
#define M5PM1_STARTUP_POLL_MS     10

static i2c_master_dev_handle_t s_dev = NULL;

esp_err_t m5pm1_init(void)
{
    esp_err_t err = i2c_bus_add_device(M5PM1_I2C_ADDR, M5PM1_I2C_SPEED_HZ, &s_dev);
    if (err != ESP_OK) {
        return err;
    }

    /*
     * デバイス ID を読んで、M5PM1 が応答するか確認します。
     * 電源 ON 直後は M5PM1 の中のマイコンがまだ起動中で応答しないことがあるので、
     * 正しい ID が読めるまで少しずつ待ちながら繰り返します。
     */
    uint16_t device_id = 0;
    bool id_read = false;  /* 一度でも ID を読めたかどうかです。 */
    int waited_ms = 0;
    while (true) {
        uint8_t id[2] = {0};
        err = i2c_bus_read_reg(s_dev, REG_DEVICE_ID, id, sizeof(id));
        if (err == ESP_OK) {
            id_read = true;
            device_id = (uint16_t)((id[1] << 8) | id[0]);
            if (device_id == M5PM1_DEVICE_ID) {
                break;
            }
        }
        if (waited_ms >= M5PM1_STARTUP_WAIT_MAX_MS) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(M5PM1_STARTUP_POLL_MS));
        waited_ms += M5PM1_STARTUP_POLL_MS;
    }
    if (!id_read) {
        ESP_LOGE(TAG, "M5PM1 が応答しません（%d ms 待ちました）: %s", waited_ms, esp_err_to_name(err));
        return (err != ESP_OK) ? err : ESP_FAIL;
    }
    if (device_id != M5PM1_DEVICE_ID) {
        ESP_LOGW(TAG, "デバイス ID が想定と違います: 0x%04X（%d ms 待ちました）", device_id, waited_ms);
    }
    ESP_LOGI(TAG, "M5PM1 の応答を確認しました（%d ms 待ちました）", waited_ms);

    /* アイドル時の I2C スリープとウォッチドッグを止め、常に応答するようにします。 */
    i2c_bus_write_reg8(s_dev, REG_I2C_CFG, 0x00);
    i2c_bus_write_reg8(s_dev, REG_WDT_CNT, 0x00);

    /* GPIO0〜2 を「普通の GPIO」機能にします（FUNC0 の下位 6 ビットを 00 にします）。 */
    err = i2c_bus_update_bits(s_dev, REG_GPIO_FUNC0, 0x3F, 0x00);
    if (err != ESP_OK) {
        return err;
    }
    /* GPIO0〜2 を入力にします。 */
    err = i2c_bus_update_bits(s_dev, REG_GPIO_MODE, BUTTON_BITS, 0x00);
    if (err != ESP_OK) {
        return err;
    }

    ESP_LOGI(TAG, "M5PM1 を初期化しました（ID: 0x%04X）", device_id);
    return ESP_OK;
}

esp_err_t m5pm1_read_buttons(uint8_t *pressed_bits)
{
    uint8_t in = 0;
    esp_err_t err = i2c_bus_read_reg8(s_dev, REG_GPIO_IN, &in);
    if (err != ESP_OK) {
        return err;  /* 読み取りに失敗したときは、押されたと誤判定しないよう何も返しません。 */
    }
    /* ボタンは押すと LOW なので、ビットを反転して「1 = 押されている」にします。 */
    *pressed_bits = (uint8_t)(~in) & BUTTON_BITS;
    return ESP_OK;
}
