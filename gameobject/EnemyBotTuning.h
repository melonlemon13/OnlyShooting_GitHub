#pragma once

#include "../system/CommonTypes.h"
#include "../system/WeaponTuningDesc.h"

/**
 * @file EnemyBotTuning.h
 * @brief Bot（EnemyBot）の調整できる値（体力・動き・被弾・倒れる・当たり判定・体力バー）を、まとめて持つ（11/30）
 * @details
 *   調整パネルの対象「Bot」に出す。保存先は、武器・全体設定と同じ weapon_tuning.ini。
 *   以前は、体力・動ける範囲・横歩きが合う速さが EnemyBot の定数で、動き（速さ・加速）と体力バーの値は、全体設定（GlobalTuning）にあった。
 *   全体設定から移した値は、ini のキー（"global.healthBar.width" など）を、そのままにしてある（保存してあった値が、そのまま読み込まれる）。
 *   Release・Submission では、パネルが無いので、この初期値で動く（「全部をソースコードへ書き込む」で、このヘッダーの初期値を書き換える）。
 *
 *   ※ 変数の名前は、このファイルの中で、すべて重複しないようにしてある
 *     （「全部をソースコードへ書き込む」が、名前で、初期値の行を探すため）。
 *   ※ 「名前 ＝ 値」の形は、初期値の行にだけ書くこと（説明のコメントには、書かない）。
 */
struct EnemyBotTuningValues
{
	// ---- 体力 ----
	// パネルで変えると、今いる Bot にも、すぐ効く（変えた瞬間に、新しい最大 HP の満タンに戻る）
	float botMaxHp = 200.0f ;					// 最大 HP（整数に丸めて使う）

	// ---- 動き（左右の動き。台形：加速→一定の速さ→減速）----
	float botStrafeRange = 2.00f ;				// 動ける範囲（m）。中心から左右へ、この距離まで。切り返す位置は、この中から選ぶ
	float enemyStrafeSpeed = 3.00f ;				// 一定に進む間の速さ（m/秒）。前のサイン波の、一番速い速さと同じ
	float enemyStrafeAccelSeconds = 0.15f ;		// 止まった状態から、一定の速さまで加速する時間（秒）。切り返す前の減速も、同じ時間
	float botStrafeAnimMatchSpeed = 1.67f ;		// 横歩きの動きが、そのままの速さ（1倍）で再生された時に合う、移動の速さ（m/秒）。素材の、地面についた足が下がる速さ

	// ---- 被弾の反応（11/30。Mixamo の Getting Hit の一部分を、体全体で混ぜる）----
	float botHitRangeStart = 0.50f ;				// 使う範囲の始め（秒。素材の中の時間）
	float botHitRangeEnd = 1.10f ;				// 使う範囲の終わり（秒。素材の中の時間）
	float botHitPlaybackSpeed = 2.00f ;			// 再生の速さ（倍）。反応の長さ ＝（終わり − 始め）÷ この値（初期値 2倍で 0.3秒。最初の1倍（0.6秒）は、遅すぎて違和感があった）
	float botHitBlendMax = 1.00f ;				// 一番強い時の、混ぜる割合（0〜1。1 ＝ 被弾の姿勢そのもの）
	float botHitFadeInSeconds = 0.05f ;			// 混ぜ始めて、一番強い割合になるまでの時間（秒）
	float botHitFadeOutSeconds = 0.10f ;			// 反応の最後の、この時間で、割合を 0 へ戻す（秒。反応を 0.3秒に縮めた時に、0.2 から変えた）

	// ---- 倒れる動き（12/1。Mixamo の Dying Backwards の一部分。倒れ終わったら、すぐ消える）----
	float botDeathRangeStart = 0.50f ;			// 使う範囲の始め（秒。素材の中の時間）。0〜0.5秒は、立ったまま
	float botDeathRangeEnd = 2.60f ;				// 使う範囲の終わり（秒）。2.6秒より後は、横たわったまま
	float botDeathPlaybackSpeed = 2.50f ;			// 再生の速さ（倍）。倒れる長さ ＝（終わり − 始め）÷ この値
	float botDeathBlendSeconds = 0.15f ;			// 倒された瞬間の姿勢から、倒れる動きへ移るのにかける時間（秒）

	// ---- 当たり判定の太さ（12/1。判定の形は、動きの骨に合わせて動く。初期値は、11/24 に体の頂点を測って決めた値）----
	float botHitboxHeadRadius = 0.125f;			// 頭の球の半径（m）
	float botHitboxBodyRadius = 0.21f;			// 胴のカプセル（腰〜胸）の半径（m）
	float botHitboxUpperArmRadius = 0.085f;		// 上腕のカプセル（肩〜肘）の半径（m）
	float botHitboxForeArmRadius = 0.085f;		// 前腕のカプセル（肘〜手首）の半径（m）
	float botHitboxThighRadius = 0.095f;		// 太もものカプセル（足の付け根〜膝）の半径（m）
	float botHitboxShinRadius = 0.095f;			// すねのカプセル（膝〜足首）の半径（m）

	// ---- 体力バー（EnemyHealthBar。頭の上に出す。大きさは、画面の高さ 1080 を基準にしたピクセルで、基準の距離にいる時の値）----
	// ※ 11/28：距離に応じて、実際の遠近と同じ割合で大きさが変わるようにした（距離が2倍なら、半分の大きさ）
	float healthBarWidth = 120.0f ;				// バーの幅（ピクセル）。斜めの端は、含まない
	float healthBarHeight = 10.0f ;				// バーの高さ（ピクセル）
	float healthBarSlant = 6.0f ;				// 左右の端の斜め（ピクセル）。上の辺を、下の辺より、この分だけ右へずらす。0 で、長方形
	float healthBarFrame = 2.0f ;				// 黒い枠の太さ（ピクセル）
	float healthBarAboveHead = 0.15f ;			// 頭の上へ、どれだけ上げて出すか（m）
	float healthBarReferenceDistance = 10.0f ;	// 基準の距離（m）。Bot がこの距離にいる時に、上の幅・高さ・斜め・枠の太さの大きさで出る
	float healthBarMinWidth = 100.0f ;			// 幅の下限（ピクセル）。遠くても、この幅より小さくしない（高さ・斜め・枠も、同じ割合で止まる。11/28）
	float healthBarMaxWidth = 140.0f ;			// 幅の上限（ピクセル）。近くても、この幅より大きくしない（高さ・斜め・枠も、同じ割合で止まる。11/28）
	float damageNumberSize = 24.0f ;				// ダメージ数字（累計）の文字の大きさ（ピクセル。基準の距離での値。バーと同じ割合で変わる。11/29）
	float damageNumberResetSeconds = 1.00f ;		// 最後に当ててから、この秒数がたつと、累計のダメージを 0 に戻す（11/29）
};

namespace EnemyBotTuning
{
	// Bot の値。調整パネルが、実行中に書き換える（最初に呼ばれた時に、ini を読み込む）
	EnemyBotTuningValues& Get();

	// 調整パネル（対象「Bot」）に出す、値の表
	WeaponTuningDesc& GetDesc();
}
