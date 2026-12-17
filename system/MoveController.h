#pragma once

#include	<cstdint>
#include	"CommonTypes.h"

class FPSCamera;	// 前方宣言（Forward/Rightを使うだけなのでヘッダ依存を減らす）

/**
 * @class MoveController
 * @brief プレイヤーの移動量を計算するクラス
 * @details
 *   【現時点(このステップ)でやっていること】
 *     ・WASDキーで、カメラの向きを基準にした水平面（XZ平面）の移動
 *     ・重力による落下、Spaceキーでのジャンプ（縦方向の速度を内部で保持する）
 *     ・しゃがみ：Ctrlを押している間は、しゃがむ。Cキーを押すたびに、しゃがむ・立つを切り替える（Ctrlと、どちらでもよい）。
 *       しゃがんでいる間は、スプリントできず、歩きの速さが moveCrouchSpeedMultiplier 倍になる。
 *       ジャンプは、Ctrlを押していればしゃがんだまま、押していなければ（Cで切り替えた状態なら）しゃがみを解除して跳ぶ。
 *       走ろうとした瞬間（Shift＋前進入力）も、Ctrlを押していなければ（Cで切り替えた状態なら）しゃがみを解除して、走り出す。
 *     ・スプリント：Shiftを押していて、前へ進む入力がある時だけ（W、前斜めのW+A・W+D）。左右だけ・後ろ・後ろ斜めでは、走らない。
 *       視点の高さ・腰撃ちの拡散への反映は、Player 側が GetCrouchAmount() を見て行う
 *   【まだやっていないこと（次のステップ以降で追加）】
 *     ・壁との当たり判定（Collision::ResolveCapsuleAABBを使った押し戻し）※実装済みだがPlayer側
 *     ・スライディング・マントル
 */
class MoveController
{
public:
	MoveController() = default;

	// 1フレーム分の移動量（ワールド座標での変位）を計算して返す
	// 呼び出し側でこの戻り値をGameObjectの位置に加算する
	//   delta  : フレーム経過時間（マイクロ秒）
	//   camera : 移動の向きの基準にするカメラ（GetForward/GetRightを使用する）
	//   speedMultiplier : 持っている武器による、移動の速さの倍率（1.0 ＝ 変わらない、0.9 ＝ 10%遅い）。
	//                     歩き・スプリント・しゃがみ歩きの全部に、同じ割合で掛かる
	// ※内部で縦方向の速度(m_verticalVelocity)を更新するため、constではなくなった
	Vector3 CalcMoveDelta(uint64_t delta, const FPSCamera& camera, float speedMultiplier = 1.0f);

	// 接地しているかどうかを外部（Player側の床判定）から伝える
	// ・trueにすると、縦方向の速度がリセットされる（重力が蓄積しなくなる）
	// ・trueの間にジャンプ入力があれば、JUMP_SPEEDを縦速度にセットする
	void SetGrounded(bool grounded) { m_isGrounded = grounded; }

	// 落下・ジャンプの勢いを、0 にする（場所を移る時に使う）
	void ResetVerticalVelocity() { m_verticalVelocity = 0.0f; }

	// しゃがんでいるか（Ctrlを押している間、または、Cで切り替えた状態）
	bool IsCrouching() const { return m_isCrouching; }

	// しゃがみの度合い（0：立っている、1：しゃがみ切った）。moveCrouchTransitionSeconds かけて、なめらかに変わる
	float GetCrouchAmount() const { return m_crouchAmount; }

private:

	// 重力加速度（1秒あたりの速度変化量。マイナス＝下向き）
	// ※ 現実の重力（9.8）より強くして、ジャンプを、ふわっとさせすぎず、引き締めている。
	//   11/13：-9.8 → -17.0（高さ0.9m・浮く時間0.65秒）にしたあと、「もう少し長く浮いて、少し高く」という希望で、-14.2 にした
	// → GlobalTuning::Get().moveGravity（初期値 -14.2f。調整パネルの「全体設定」で変えられる）

	// ジャンプ初速（1秒あたりの上昇速度）
	// ※ 最高の高さは、約1.0m、浮いている時間は、約0.77秒（以前は、初速5.0・重力9.8で、約1.3m・約1.0秒だった）。
	//   式（初速² ÷ (2 × 重力の大きさ)）では 5.22² ÷ 28.4 ＝ 約0.96m だが、ゲームは、1フレームごとに速度と位置を更新する
	//   ため、少し高くなる。60FPS（ゲームの固定フレームレート）で、約1.003m（65FPSなら、ちょうど1.0m）になることを、同じ計算を再現して確かめた
	//   高さ・浮く時間を変える時は、この2つを一緒に変える（高さ ≒ 初速² ÷ (2×重力)、浮く時間 ≒ 2×初速 ÷ 重力）
	// → GlobalTuning::Get().moveJumpSpeed（初期値 5.22f。調整パネルの「全体設定」で変えられる）

	float m_verticalVelocity = 0.0f;	// 現在の縦方向の速度
	bool  m_isGrounded = false;		// 接地しているか（Player側からSetGroundedで更新される）

	// 歩行速度（1秒あたりの移動量）
	// → GlobalTuning::Get().moveWalkSpeed（初期値 3.0f。調整パネルの「全体設定」で変えられる）

	// スプリント倍率（Shift長押し時にWALK_SPEEDへ掛ける倍率）
	// → GlobalTuning::Get().moveSprintMultiplier（初期値 1.6f。調整パネルの「全体設定」で変えられる）

	// ---- しゃがみ ----
	// しゃがんでいる間の、歩きの速さの倍率（WALK_SPEEDへ掛ける）
	// → GlobalTuning::Get().moveCrouchSpeedMultiplier（初期値 0.7f。調整パネルの「全体設定」で変えられる）

	// 立つ↔しゃがむ が、切り替わるまでの時間（秒）
	// → GlobalTuning::Get().moveCrouchTransitionSeconds（初期値 0.12f。調整パネルの「全体設定」で変えられる）

	bool  m_prevSprintIntent = false;	// 前のフレームで、走ろうとしていたか（Shift＋前進入力）。「走ろうとした瞬間」を見つけるため
	bool  m_crouchToggled = false;	// Cキーで切り替えた「しゃがみ」の状態（Ctrlとは別に持つ）
	bool  m_isCrouching = false;	// 今、しゃがんでいるか（Ctrl長押し または 切り替えの状態）
	float m_crouchAmount = 0.0f;	// しゃがみの度合い（0〜1）。目標へ、moveCrouchTransitionSeconds かけて近づく
};