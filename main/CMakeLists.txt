# main コンポーネントのソース一覧です。
# 外部ライブラリは使わず、各デバイスのドライバもこの中に含めています。
idf_component_register(
    SRCS
        "main.c"
        "i2c_bus.c"
        "m5pm1.c"
        "m5ioe1.c"
        "tm1680.c"
        "bmi270.c"
        "bmi270_config.c"
        "buttons.c"
        "shake.c"
        "life.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES esp_driver_i2c esp_hw_support esp_timer
)
