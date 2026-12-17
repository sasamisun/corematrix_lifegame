/*
 * i2c_bus.c - 本体内部の I2C バスを扱う小さな共通処理です。
 *
 * ESP-IDF v5.x の新しい I2C ドライバ（driver/i2c_master.h）を使っています。
 * M5PM1 は「一瞬だけ応答しない（NACK を返す）」ことがあるため、
 * 読み書きは失敗しても数回まで自動でやり直すようにしています。
 */
#include "i2c_bus.h"

#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "i2c_bus";

/* 1 回の通信を待つ最大時間（ミリ秒）です。 */
#define I2C_TIMEOUT_MS   50
/* 通信に失敗したときにやり直す回数です。 */
#define I2C_RETRY_COUNT  3

/* バスのハンドルです。i2c_bus_init() で作られます。 */
static i2c_master_bus_handle_t s_bus = NULL;

esp_err_t i2c_bus_init(void)
{
    if (s_bus != NULL) {
        return ESP_OK;  /* すでに初期化済みです。 */
    }

    i2c_master_bus_config_t cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = I2C_BUS_SDA_GPIO,
        .scl_io_num = I2C_BUS_SCL_GPIO,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        /* 基板上にもプルアップ抵抗がありますが、念のため内部プルアップも有効にします。 */
        .flags.enable_internal_pullup = true,
    };
    esp_err_t err = i2c_new_master_bus(&cfg, &s_bus);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "I2C バスの初期化に失敗しました: %s", esp_err_to_name(err));
    }
    return err;
}

esp_err_t i2c_bus_add_device(uint8_t addr, uint32_t speed_hz, i2c_master_dev_handle_t *out_handle)
{
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = addr,
        .scl_speed_hz = speed_hz,
    };
    return i2c_master_bus_add_device(s_bus, &dev_cfg, out_handle);
}

esp_err_t i2c_bus_write_raw(i2c_master_dev_handle_t dev, const uint8_t *data, size_t len)
{
    esp_err_t err = ESP_FAIL;
    for (int retry = 0; retry < I2C_RETRY_COUNT; ++retry) {
        err = i2c_master_transmit(dev, data, len, I2C_TIMEOUT_MS);
        if (err == ESP_OK) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(1));  /* 少し待ってからやり直します。 */
    }
    return err;
}

esp_err_t i2c_bus_read_reg(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t *data, size_t len)
{
    esp_err_t err = ESP_FAIL;
    for (int retry = 0; retry < I2C_RETRY_COUNT; ++retry) {
        /* レジスタ番号を送ってから、続けてデータを受け取ります（リピートスタート）。 */
        err = i2c_master_transmit_receive(dev, &reg, 1, data, len, I2C_TIMEOUT_MS);
        if (err == ESP_OK) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(1));
    }
    return err;
}

esp_err_t i2c_bus_write_reg(i2c_master_dev_handle_t dev, uint8_t reg, const uint8_t *data, size_t len)
{
    /* 「レジスタ番号 + データ」を 1 つのバッファにまとめて送ります。 */
    uint8_t buf[1 + 256];
    if (len > 256) {
        return ESP_ERR_INVALID_SIZE;
    }
    buf[0] = reg;
    memcpy(&buf[1], data, len);
    return i2c_bus_write_raw(dev, buf, len + 1);
}

esp_err_t i2c_bus_write_reg8(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t value)
{
    return i2c_bus_write_reg(dev, reg, &value, 1);
}

esp_err_t i2c_bus_read_reg8(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t *value)
{
    return i2c_bus_read_reg(dev, reg, value, 1);
}

esp_err_t i2c_bus_update_bits(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t mask, uint8_t value)
{
    uint8_t current = 0;
    esp_err_t err = i2c_bus_read_reg8(dev, reg, &current);
    if (err != ESP_OK) {
        return err;
    }
    const uint8_t updated = (uint8_t)((current & ~mask) | (value & mask));
    return i2c_bus_write_reg8(dev, reg, updated);
}
