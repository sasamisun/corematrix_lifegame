/*
 * buttons.h - A/B/C ボタンの「押した瞬間」を検出する処理です。
 *
 * ボタンの生の状態は M5PM1 から I2C で読み取ります。
 * チャタリング（接点のばたつき）で 1 回の押下が何回にも数えられないよう、
 * 同じ状態が 2 回続いたときだけ確定させています。
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ボタンを表すビットです。 */
#define BUTTON_A  0x01
#define BUTTON_B  0x02
#define BUTTON_C  0x04

/*
 * ボタンの状態を更新し、「今回新しく押されたボタン」のビットを返します。
 * 10ms 程度の間隔で繰り返し呼んでください。
 */
uint8_t buttons_poll(void);

/*
 * 今押されたままになっているボタンのビットを返します（チャタリング除去済み）。
 * 長押しの判定に使います。buttons_poll() のあとに呼んでください。
 */
uint8_t buttons_held(void);

#ifdef __cplusplus
}
#endif
