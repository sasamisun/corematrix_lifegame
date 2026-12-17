/*
 * life.h - ライフゲーム本体（盤面と世代計算）です。
 *
 * 【ルール】コンウェイの標準ルール（B3/S23）です。
 *   ・死んでいるセルは、まわり 8 マスにちょうど 3 個生きたセルがあれば誕生します。
 *   ・生きているセルは、まわりに 2 個か 3 個生きたセルがあれば生き残ります。
 *   ・それ以外は死にます（過疎・過密）。
 *
 * 【端の扱い】盤面はトーラス（上下・左右の端がつながった世界）です。
 *   右端から出たグライダーは左端から戻ってきます。
 */
#pragma once

#include <stdint.h>

#include "shake.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 盤面の大きさです（CoreMatrix の LED と同じ 16x16 です）。 */
#define LIFE_WIDTH   16
#define LIFE_HEIGHT  16

/* 現在の盤面です。1 なら生きているセル、0 なら死んでいるセルです。 */
extern uint8_t life_grid[LIFE_HEIGHT][LIFE_WIDTH];

/* 選べるパターンの総数を返します（文字パターン + ランダム配置 1 つ）。 */
int life_pattern_total(void);

/*
 * 指定した番号のパターンを盤面に読み込みます。
 * 最後の番号（life_pattern_total() - 1）はランダム配置です。
 * 戻り値はパターンの名前です。
 */
const char *life_load_pattern(int index);

/* 盤面を 1 世代進めます。 */
void life_step(void);

/* 生きているセルの数を返します。 */
int life_count_alive(void);

/*
 * 振った方向に新しいセルを生み出します。
 * 振る前に生きていた各セルについて、振った方向のとなりのセルが空いていれば、
 * spawn_percent % の確率で新しいセルを生みます。
 * 戻り値は、新しく生まれたセルの数です。
 */
int life_spawn_toward(shake_dir_t dir, uint32_t spawn_percent);

#ifdef __cplusplus
}
#endif
