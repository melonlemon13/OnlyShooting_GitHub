#pragma once

#include "../system/WeaponTuningDesc.h"

/**
 * @file ChallengeTuning.h
 * @brief 射撃訓練場のチャレンジの、調整できる値をまとめて持つ
 * @details
 *   調整パネルの対象「チャレンジ」に出す。保存先は、武器・全体設定と同じ weapon_tuning.ini。
 *   Release・Submission では、パネルが無い時も、この初期値で動く（「全部をソースコードへ書き込む」で、このヘッダーの初期値を書き換える）。
 *
 *   ※ 変数の名前は、このファイルの中で、すべて重複しないようにしてある
 *     （「全部をソースコードへ書き込む」が、名前で、初期値の行を探すため）。
 *   ※ 「名前 ＝ 値」の形は、初期値の行にだけ書くこと（説明のコメントには、書かない）。
 */
struct ChallengeTuningValues
{
	// ---- 共通 ----
	float challengeTimeLimit = 60.0f ;			// 制限時間（秒）。最初の1発から数える
	float challengeTableReach = 0.90f ;			// 台の端から、この距離（m。水平）より近いと、始める・やめる操作ができる
	float challengeResultInputDelay = 1.00f ;		// 結果が出てから、閉じられるようになるまでの時間（秒）

	// ---- フリック ----
	float scoutActiveCount = 3.0f ;				// 同時に有効な（青い）的の数（整数に丸めて使う）
	float scoutTableX = -7.70f ;				// 台の位置（X。ワールド座標。始める・やめる、どちらも、この台）
	float scoutTableZ = 0.00f ;				// 同じく、Z
};

namespace ChallengeTuning
{
	// 今の値
	ChallengeTuningValues& Get();

	// 調整パネル用の、値の表
	WeaponTuningDesc& GetDesc();
}
