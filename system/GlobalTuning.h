#pragma once

#include "CommonTypes.h"
#include "WeaponTuningDesc.h"

/**
 * @file GlobalTuning.h
 * @brief 武器に属さない「気持ちよさ」の値（移動・視点・揺れ・反動の戻りなど）を、まとめて持つ
 * @details
 *   以前は、MoveController や Player の static constexpr（コンパイル時に決まる定数）だった。
 *   調整パネルで、実行中に変えられるよう、普通のメンバ変数にして、この構造体にまとめた。
 *   値の初期値は、以前の定数と同じ。調整パネルの「全体設定」で変えて、ini に保存できる。
 *   Release・Submission では、パネルが無いので、この初期値で動く（「全部をソースコードへ書き込む」で、書き換える）。
 *
 *   ※ 変数の名前は、このファイルの中で、すべて重複しないようにしてある
 *     （「全部をソースコードへ書き込む」が、名前で、初期値の行を探すため）。
 *   ※ 「名前 ＝ 値」の形は、初期値の行にだけ書くこと（説明のコメントには、書かない）。
 */
struct GlobalTuningValues
{
	// ---- 移動 ----
	float moveGravity = -14.20f ;
	float moveJumpSpeed = 5.22f ;
	float moveWalkSpeed = 3.00f ;
	float moveSprintMultiplier = 1.60f ;
	float moveCrouchSpeedMultiplier = 0.70f ;
	float moveCrouchTransitionSeconds = 0.120f ;

	// ---- 視点の高さ・しゃがみ ----
	float eyeHeightStand = 1.60f ;
	float eyeHeightCrouch = 1.10f ;
	float crouchSpreadMultiplier = 0.60f ;

	// ---- 移動の揺れ ----
	float bobReferenceSpeed = 3.00f ;
	float bobMaxSpeedRatio = 1.60f ;
	float bobFadeSpeed = 20.0f ;

	// ---- 呼吸の揺れの判定 ----
	float breathMoveSpeedLimit = 0.10f ;
	float breathRecoilPosLimit = 0.0005f ;
	float breathRecoilAngleLimit = 0.0005f ;
	float breathRecoilVelLimit = 0.010f ;

	// ---- マウス ----
	float mouseDegPerCount = 0.0220f ;
	float mouseGameSensitivity = 1.20f ;

	// ---- 当たり判定・地面 ----
	float playerRadius = 0.50f ;
	float playerHeight = 1.80f ;
	float groundY = 0.00f ;

	// ---- 取り出し ----
	float drawDrop = 0.30f ;
	float drawPitch = -0.7000f ;

	// ---- 持っていない武器の自動リロード ----
	float autoReloadDelay = 4.0f ;

	// ---- 撃破ボーナス（Bot を倒すと、しばらくの間、リロードと移動が速くなる）----
	float killBonusDuration = 4.0f ;			// 続く時間（秒）。倒すたびに、この長さに戻る（重ならない）
	float killBonusReloadSpeedPercent = 30.0f ;	// リロードの速さの上がり幅（%）。30 ＝ 30%速い（リロード時間は 1÷1.3）
	float killBonusMoveSpeedPercent = 15.0f ;	// 移動の速さの上がり幅（%）

	// ---- 弾道（光の筋。BulletTracer）----
	float tracerLength = 4.0f ;			// 筋の長さ（m）。先端から、尾までの長さ。弾が速くて、1フレームの移動が、これより長い時は、すき間が出ないよう、自動で延ばす
	float tracerWidth = 0.008f ;			// 筋の太さ（m）。ぼかした板の幅なので、はっきり見える芯は、この6割ほど
	float tracerMinWidthRatio = 0.0022f ;	// 遠くでの、筋の最小の太さ（カメラからの距離に対する割合）。0.0035 なら、画面で約2ピクセル（1080p・視野角90°）。小さいと、遠くで1ピクセルに満たず、暗く・消えて見える。0 で、なし
	float tracerHeadSize = 0.020f ;			// 筋の先端（実弾の位置）の、光の点の大きさ（m）。遠くでは、最小の大きさ（最小の太さの2倍）になる。0 で、点なし
	float tracerFadeStart = 60.0f ;		// 光の筋が、薄くなり始める距離（m。カメラから、筋までの距離）。実弾は、そのまま飛ぶ（見えなくなるだけ）
	float tracerFadeEnd = 100.0f ;		// 光の筋が、完全に見えなくなる距離（m）。空に撃った時に、筋が、遠くまでずっと残らないようにする。開始の距離以下にすると、ここで、急に消える
	float tracerBrightness = 0.45f ;		// 筋の明るさ（1.0 ＝ 最大）。目立ちすぎない、控えめな値。上げると、はっきり見える
	float tracerColorR = 1.00f ;			// 筋の色（赤。0〜1）。初期値は、黄みがかった橙（APEX のような、実銃の曳光弾の色）
	float tracerColorG = 0.72f ;			// 筋の色（緑）
	float tracerColorB = 0.30f ;			// 筋の色（青）

	// ※ 敵の体力バー・敵の左右の動きの値は、11/30 に、Bot の表（gameobject/EnemyBotTuning.h）へ移した

	// ---- 銃の反動のバネ ----
	float vmRecoilStiffness = 1100.0f ;
	float vmRecoilDamping = 40.0f ;
	float vmRecoilPivotDist = 0.20f ;
	float vmRecoilStackMax = 3.00f ;

	// ---- スライドへのスコープの追従 ----
	float slideScopeFollowHip = 1.00f ;
	float slideScopeFollowAds = 0.00f ;

	// ---- 視点の反動と戻り ----
	float recoilStepBackInterval = 0.050f ;
	float cameraRecoilKickSeconds = 0.060f ;			// 撃った時に、視点が跳ねる動きの長さの目安（秒）
	float cameraRecoilRecoveryDelay = 0.40f ;
	float cameraRecoilRecoveryMinSeconds = 0.10f ;	// 戻りきるまでの時間（秒）。反動が小さい時
	float cameraRecoilRecoveryMaxSeconds = 0.30f ;	// 戻りきるまでの時間（秒）。反動が大きい時
	float cameraRecoilRecoveryFullAngleDeg = 10.0f ;	// 反動がこの角度（度）以上なら、最長の時間にする

	// ---- 拡散の戻り ----
	float diffusionRecoveryDelay = 0.40f ;
	float diffusionRecoverySpeed = 0.30f ;
	float airDiffusionTransitionSeconds = 0.15f ;	// 空中の拡散が、足され切る（地上へ戻り切る）までの時間（秒）。急に変わらないよう、なめらかに動かす

	// マウス感度（ラジアン）。計算で決まる値なので、調整パネルの行ではなく、ここで計算する
	// （1カウントの回転量［度］ × ゲーム内感度 × π / 180）
	float MouseSensitivity() const { return mouseDegPerCount * mouseGameSensitivity * (PI / 180.0f); }
};

namespace GlobalTuning
{
	// 全体設定の値。調整パネルが、実行中に書き換える（最初に呼ばれた時に、ini を読み込む）
	GlobalTuningValues& Get();

	// 調整パネル（「全体設定」）に出す、値の表
	WeaponTuningDesc& GetDesc();
}
