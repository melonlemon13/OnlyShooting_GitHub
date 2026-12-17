#pragma once

#include "CommonTypes.h"
#include "FPSCamera.h"
#include "../gameobject/Player.h"

// 光の筋・着弾の火花など、「カメラの方を向く板（ビルボード）」を描くために必要な、今のカメラの情報
struct EffectView
{
	Vector3 eye{ 0.0f, 0.0f, 0.0f };		// カメラの位置
	Vector3 forward{ 0.0f, 0.0f, 1.0f };	// カメラの前
	Vector3 right{ 1.0f, 0.0f, 0.0f };		// カメラの右
};

// 今のカメラの情報の取り方
// ・タイトル画面のように、Player がいないシーンは、自分のカメラを SetOverride で教える
// ・上書きがあれば、それを使う（Player がいても、そちらを優先する）。
//   ※ 起動時に、訓練場を、タイトルの裏で先に作っておく（SceneManager::Prepare）ので、
//     タイトルを出している間も、まだ出番の来ていない Player が、存在している。そのカメラは、動いていないので、使ってはいけない
// ・上書きが無ければ、Player のカメラ
namespace EffectViewSource
{
	inline bool s_hasOverride = false;
	inline EffectView s_override{};

	// カメラの位置と、注視点から、上書きの情報を作る（毎フレーム呼ぶ）
	inline void SetOverride(const Vector3& eye, const Vector3& lookat)
	{
		Vector3 forward = lookat - eye;
		forward.Normalize();
		Vector3 right = Vector3(0.0f, 1.0f, 0.0f).Cross(forward);	// FPSCamera::GetRight と同じ（Up × Forward）
		right.Normalize();

		s_override.eye = eye;
		s_override.forward = forward;
		s_override.right = right;
		s_hasOverride = true;
	}

	// 上書きをやめる（そのシーンの終了時に呼ぶ）
	inline void ClearOverride()
	{
		s_hasOverride = false;
	}

	// 今のカメラの情報を取る。どちらも無ければ false
	inline bool Get(EffectView& out)
	{
		if (s_hasOverride)
		{
			out = s_override;
			return true;
		}

		Player* player = Player::GetInstance();
		if (player == nullptr)
		{
			return false;
		}

		const FPSCamera& camera = player->GetCamera();
		out.eye = camera.GetEyePosition();
		out.forward = camera.GetForward();
		out.right = camera.GetRight();
		return true;
	}
}
