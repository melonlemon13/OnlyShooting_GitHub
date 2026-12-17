#pragma once

#include "CommonTypes.h"

/**
 * @class DebugCamera
 * @brief 注視点(pivot)の周りを周回する動作確認用カメラ
 * @details
 *   WeaponTestScene で、ビューモデル(腕・銃・スコープ)を正面以外の角度から確認するために使う。
 *   yaw/pitch/distance の3値で、pivot を見つめるカメラの位置が決まる。
 *   ・Update() … マウス移動量とホイール量を渡して周回・寄り引きする
 *   ・Reset()  … 角度・距離だけ初期値へ(pivotは保持)
 *   ・GetViewMatrix()/GetProjMatrix() … FPSCamera の描画差し替え口へ渡す
 */
class DebugCamera
{
public:
	// 注視点(見つめる中心)を設定する。毎フレーム、ビューモデルのだいたいの位置を渡す想定
	void SetPivot(const Vector3& pivot) { m_pivot = pivot; }

	// 入力から周回・寄り引きを更新する
	//   deltaYaw   : 左右の周回量[ラジアン]
	//   deltaPitch : 上下の周回量[ラジアン]
	//   zoomDelta  : 距離の変化量[m]（+ で近づく）
	void Update(float deltaYaw, float deltaPitch, float zoomDelta);

	// 角度・距離を初期値へ戻す（pivot は変えない）
	void Reset();

	Matrix4x4 GetViewMatrix() const;
	Matrix4x4 GetProjMatrix() const;

private:
	// ※ 定数名は Windows マクロ(DEFAULT_PITCH, NEAR, FAR 等)との衝突を避けた名前にしている
	// 真上・真下でひっくり返らないよう pitch を制限する角度（約±85度）
	static constexpr float ORBIT_PITCH_LIMIT = PI * 0.47f;

	static constexpr float ORBIT_MIN_DIST = 0.1f;
	static constexpr float ORBIT_MAX_DIST = 3.0f;

	static constexpr float ORBIT_INIT_YAW   = 0.0f;
	static constexpr float ORBIT_INIT_PITCH = 0.25f;	// 少し見下ろした角度から
	static constexpr float ORBIT_INIT_DIST  = 0.6f;

	static constexpr float ORBIT_FOV_DEG   = 60.0f;
	static constexpr float ORBIT_NEAR_CLIP = 0.01f;
	static constexpr float ORBIT_FAR_CLIP  = 1000.0f;

	Vector3 m_pivot{ 0.0f, 0.0f, 0.0f };
	float m_yaw      = ORBIT_INIT_YAW;
	float m_pitch    = ORBIT_INIT_PITCH;
	float m_distance = ORBIT_INIT_DIST;
};
