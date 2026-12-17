#pragma once
#include	"CommonTypes.h"
#include	"transform.h"

/**
 * @class FPSCamera
 * @brief 一人称視点(FPS)用のカメラ。yaw/pitchで視点を回転させる。
 * @details
 *   既存のCameraクラスはposition/lookatを直接指定する三人称lookat方式のため、
 *   FPS向けにyaw（左右）・pitch（上下）で視点を制御するクラスを新設した。
 *   使い方の流れ：
 *     1) Init()で視点の初期位置を設定する
 *     2) 毎フレームUpdate()にマウスのDelta（CInputManager::GetMouseDeltaX/Y）を渡す
 *     3) SetEyePosition()でプレイヤーの位置（目の高さ）を反映する
 *     4) Draw()でRendererにビュー・プロジェクション行列を設定する
 */
class FPSCamera {
public:
	FPSCamera() = default;

	// 視点の初期位置を設定して初期化する
	void Init(const Vector3& eyePosition);

	// マウスの移動量(Delta)からyaw/pitchを更新する
	//   deltaYaw   : 左右方向の回転量（マウスX方向のDeltaに感度を掛けた値を渡す）
	//   deltaPitch : 上下方向の回転量（マウスY方向のDeltaに感度を掛けた値を渡す）
	void Update(float deltaYaw, float deltaPitch);

	// ビュー・プロジェクション行列を計算してRendererに設定する
	void Draw();

	// プレイヤーの移動に合わせて視点位置を更新する
	void SetEyePosition(const Vector3& position) { m_eyePosition = position; }
	Vector3 GetEyePosition() const { return m_eyePosition; }

	// 前方・右方向ベクトルを取得する（移動計算で使用する）
	Vector3 GetForward() const;
	Vector3 GetRight() const;
	Vector3 GetUp() const { return Vector3(0.0f, 1.0f, 0.0f); }

	float GetYaw()   const { return m_yaw; }
	float GetPitch() const { return m_pitch; }

	// 視点の向きを、直接決める（場所を移る時に使う）。反動と揺れも、0 にする
	void SetLook(float yaw, float pitch)
	{
		ClearRecoil();
		m_yaw = yaw;
		m_pitch = pitch;
		m_swayYaw = 0.0f;
		m_swayPitch = 0.0f;
	}

	Matrix4x4 GetViewMatrix() const { return m_viewmtx; }
	Matrix4x4 GetProjMatrix() const { return m_projmtx; }

	// 射撃時に呼び出し、視点に反動を加える
	//   pitch : 縦方向（+ で上を向く）。PITCH_LIMITを超えないようクランプする
	//   yaw   : 横方向（+ で右を向く）。スプレーパターンの横成分。クランプ不要
	// ※ すぐには視点へ足さず、「未適用の反動」として溜める。実際の適用は、毎フレームの UpdateRecoil() が少しずつ行う
	//   （1フレームで足すと、連射でカクカクしたため）
	void AddRecoil(float pitch, float yaw);

	// 毎フレーム呼び出し、「未適用の反動」を、少しずつ視点へ足す。マウスの入力（Update）の後に呼ぶ
	//   kickSeconds : 跳ねる動きの長さの目安（秒）。小さいほど、鋭く跳ねる
	// ※ 2段で足す（12/4）：未適用の分 → 動いている分 → 視点。1段だと、撃った直後が一番速く、動き出しに角があった。
	//   2段にすると、速さが 0 から立ち上がって、ゆるやかに止まる
	void UpdateRecoil(float deltaSeconds, float kickSeconds);

	// 反動の「溜め」（未適用の分と、あとで自動で戻す予定の蓄積）を、すべて 0 にする
	// ※ 視点の向き（m_pitch / m_yaw）は動かさない。持ち替えで、前の武器の反動の影響を持ち越さないために使う
	void ClearRecoil()
	{
		m_pendingRecoilPitch = 0.0f;
		m_pendingRecoilYaw   = 0.0f;
		m_movingRecoilPitch  = 0.0f;
		m_movingRecoilYaw    = 0.0f;
		m_recoilPitch        = 0.0f;
		m_recoilYaw          = 0.0f;
		m_recoveryDuration   = 0.0f;
	}

	// 呼吸の揺れ用に、視点の向きを、ごくわずかにずらす（ラジアン）
	//   pitch : 縦方向（+ で上を向く）、yaw : 横方向（+ で右を向く）
	// ※ マウスで決まる m_yaw / m_pitch には足さず、別の値として持つ。揺れが戻っても、ずれが蓄積しないようにするため。
	//   GetForward() にだけ反映するので、描画・弾の発射方向・腕と銃の向きが、すべて同じ向きにそろう（銃はカメラに付いてくる）
	void SetSway(float pitch, float yaw) { m_swayPitch = pitch; m_swayYaw = yaw; }

	// まだ回復していない反動の蓄積が残っているか（縦・横のどちらか）
	// ※ RecoverRecoil() は、戻り終わりで、蓄積をちょうど0にするので、0かどうかで判定できる
	// ※ 未適用の反動（まだ視点に足していない分）が残っている間も true
	bool HasRecoil() const
	{
		return m_recoilPitch != 0.0f || m_recoilYaw != 0.0f ||
			m_pendingRecoilPitch != 0.0f || m_pendingRecoilYaw != 0.0f ||
			m_movingRecoilPitch != 0.0f || m_movingRecoilYaw != 0.0f;
	}

	// 毎フレーム呼び出し、蓄積している反動（縦・横）を、元の位置まで戻す（撃つのをやめて、少し経ってから呼ぶ）
	//   戻る時間は、戻り始める時の残りの量で決める：量が 0 に近いほど minSeconds、fullAngle（ラジアン）以上で maxSeconds
	//   始めと終わりがゆっくりの曲線で戻し、縦と横は、同じ進み方にする（同時に戻り終わる）
	// ※ 途中で撃つ（AddRecoil）と、戻りは中断し、次に呼んだ時に、残り全部から、時間を決め直す
	void RecoverRecoil(float minSeconds, float maxSeconds, float fullAngle, float deltaSeconds);

	// ADS時のズーム倍率を設定する(1.0なら等倍)
	// ※ 武器のGetAdsZoomMultiplier()を毎フレームPlayer側から渡してもらう想定
	void SetZoomMultiplier(float multiplier) { m_zoomMultiplier = multiplier; }

	// ビューモデル(腕・銃・スコープ)専用の、ニアクリップを縮めたプロジェクション行列を適用する
	// ※通常のニアクリップ(NEAR_PLANE)だと、ADSで思い切り近づけた時に腕モデルが
	//   クリップされて破綻するため、描画直前だけこちらに差し替える
	void ApplyViewmodelProjection(float nearPlane) const;

	// 上記で差し替えたプロジェクション行列を、通常のものに戻す
	void RestoreProjection() const;

	// 動作確認用：描画に使うビュー・プロジェクション行列を外部から差し替える。
	// ※ WeaponTestScene の周回カメラ用。GetForward()/GetEyePosition() 等は差し替えず
	//   自前のプレイヤー視点を返し続けるので、ビューモデルの位置計算はプレイ時のまま。
	void SetRenderOverride(const Matrix4x4& view, const Matrix4x4& proj)
	{
		m_hasRenderOverride = true;
		m_overrideView = view;
		m_overrideProj = proj;
	}
	void ClearRenderOverride() { m_hasRenderOverride = false; }
	bool HasRenderOverride() const { return m_hasRenderOverride; }

private:
	// 真上・真下付近で視点が反転しないように制限する角度（約±88度）
	static constexpr float PITCH_LIMIT = PI * 0.49f;

	// yawを±PIの範囲に収めるための定数
	// 上下の限界値のため
	static constexpr float TWO_PI = PI * 2.0f;

	// FPSは視野が広い方が自然なので、標準Cameraの45度より広げて90度にしている
	// 110度に変更予定
	static constexpr float FIELD_OF_VIEW_DEG = 90.0f;

	// 描画するカメラのニア・ファークリップ距離
	static constexpr float NEAR_PLANE = 0.1f;
	static constexpr float FAR_PLANE = 10000.0f;

	float m_yaw = 0.0f;		// 左右方向の回転角度（Y軸回転）
	float m_pitch = 0.0f;		// 上下方向の回転角度（X軸回転）

	Vector3 m_eyePosition{ 0.0f, 0.0f, 0.0f };	// 視点位置（プレイヤーの目の高さ）

	Matrix4x4 m_viewmtx{};
	Matrix4x4 m_projmtx{};

	float m_swayPitch = 0.0f;	// 呼吸の揺れによる、縦の向きのずれ（ラジアン）。m_pitchとは別に持つ
	float m_swayYaw   = 0.0f;	// 呼吸の揺れによる、横の向きのずれ（ラジアン）。m_yawとは別に持つ

	float m_recoilPitch = 0.0f;	// まだ回復していない縦反動量（＋が上向き）
	float m_recoilYaw   = 0.0f;	// まだ回復していない横反動量（左右どちらにも溜まるので符号あり）

	float m_pendingRecoilPitch = 0.0f;	// まだ視点に足していない縦反動（AddRecoil で溜め、UpdateRecoil で少しずつ足す）
	float m_pendingRecoilYaw   = 0.0f;	// まだ視点に足していない横反動
	float m_movingRecoilPitch  = 0.0f;	// 2段目：足している途中の縦反動（これも、まだ視点に足していない）
	float m_movingRecoilYaw    = 0.0f;	// 2段目：足している途中の横反動

	// ---- 反動の戻り ----
	float m_recoveryDuration = 0.0f;	// 今の戻りにかける時間（秒）。0 なら、戻っていない
	float m_recoveryElapsed  = 0.0f;	// 戻り始めてからの時間（秒）

	// 反動の量を、視点（m_pitch / m_yaw）と、蓄積（m_recoilPitch / m_recoilYaw）へ、実際に足す（UpdateRecoil 用）
	void ApplyRecoil(float pitch, float yaw);

	float m_zoomMultiplier = 1.0f;	// ADSのズーム倍率(1.0が腰撃ちと同じ＝等倍)

	// ---- 動作確認用：描画行列の外部差し替え ----
	bool m_hasRenderOverride = false;
	Matrix4x4 m_overrideView{};
	Matrix4x4 m_overrideProj{};
};
