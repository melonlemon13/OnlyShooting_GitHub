#pragma once

#include <cstdint>
#include "../system/CommonTypes.h"
#include "../system/transform.h"

// ---- 腕モデルの読込・アニメーション管理に必要な3つのクラス ----
// CAnimationMeshBlender : メッシュ本体＋ボーン構造を持つ（CStaticMeshの派生形）
// CAnimationData        : メッシュ本体とは別ファイルの「アニメーションだけ」を読み込む
// CAnimationObject      : 上2つを結びつけ、毎フレームのボーン行列計算・描画をまとめる
#include "../system/CAnimationMeshBlender.h"
#include "../system/CAnimationData.h"
#include "../system/CAnimationObject.h"

// 腕のアニメーション（武器ごとに違う）のファイル名
struct ArmsAnimPaths
{
	const char* basePose;	// 静止ポーズ
	const char* fire;		// 発射モーション
	const char* reload;	// リロードモーション
};

/**
 *   【このクラスの役割】
 *     腕モデル（FP_Arms.fbx）のメッシュ・ボーン構造・アニメーション状態管理を
 *     一手に引き受ける。元々はViewModelが直接持っていたが、ViewModelを
 *     「渡されたものを描画するだけ」の薄いクラスにするために切り出した。
 *
 *     ・BasePose（静止ポーズ用の1コマだけのアニメーション）を基本とし、
 *       Fire/Reloadのワンショットアニメーションを必要に応じて再生する
 *     ・テクスチャは自動解決に失敗するため、手動で読み込んで貼り付けている
 *     ・スキニング（ボーン変形）用のシェーダー登録・セットも、腕の描画と
 *       一体の関心事としてこのクラスで行う
 */
class Arms
{
public:
	Arms() = default;

	// メッシュ読込・シェーダー登録・静止ポーズの設定を行う（起動時に1回だけ呼ぶ）
	// ※ 腕のメッシュは全武器で共通。アニメーションだけ、武器ごと（ピストル用・ライフル用…）に渡す
	void Init(const ArmsAnimPaths& animPaths);

	// ボーン行列を更新する（毎フレーム呼ぶ。BasePoseは1コマだけなので実際は変化しない）
	void Update(uint64_t delta);

	// 指定されたワールド行列の通りに、腕モデルを描画する
	// ※位置・向きの計算は呼び出し側（Player）で行い、渡されたものをそのまま受け取るだけ
	void Draw(const Matrix4x4& worldMatrix);

	// 腕のボーン（"hand_item_r"）の、腕モデル自身のローカル空間内でのワールド行列を取得する
	// これに、腕モデル全体のワールド行列（Player::Draw()で計算されたもの）を
	//   掛け合わせることで、銃の実際のワールド行列が求まる
	Matrix4x4 GetGunAttachBoneMatrix() const
	{
		return m_ArmMesh.GetBoneWorldMatrix("hand_item_r");
	}

	// 発射モーションを再生する（Playerから、発射に成功した時に呼ぶ）
	void PlayFire();

	// リロードモーションを再生する（Playerから、リロード開始時に呼ぶ）
	//   playSeconds : このリロードに掛かる時間（秒）。アニメーションの再生速度を変えて、この時間にぴったり終わらせる
	//                 （武器側のリロード完了のタイミングと、アニメーションの終わりを、そろえるため）。0以下なら、元の速度で再生する
	void PlayReload(float playSeconds);

	// 発砲・リロードの途中でも、腕を静止ポーズへ戻す（武器の持ち替えで外す時に、Player から呼ぶ）
	void ResetAnimation();

	int m_debugFireCallCount = 0;

	// 動作確認用：今の腕アニメーション状態を取得する
	int GetArmAnimStateForDebug() const { return (int)m_ArmAnimState; }

	// Fireアニメーションの長さ（秒）を取得する
	float GetFireAnimationDuration() const { return GetAnimationDurationSeconds(m_FireAnim); }

	// 動作確認用：現在のワンショットアニメーションの経過時間を取得する
	float GetArmAnimTimerForDebug() const { return m_ArmAnimTimer; }

	// ※ 腕モデル自身の向き補正値（Arm Rot）は、武器ごとに持つ（IWeapon::GetArmRotationOffset）。
	//   腕のアニメーションのファイルが、武器ごとに別で、補正が必要な向きも別のため。調整パネルの表に入れて、ini に保存する

private:
	CAnimationMeshBlender m_ArmMesh;	// 腕のメッシュ＋ボーン構造
	CAnimationData m_BasePoseData;	// BasePoseアニメーションの読込先
	CAnimationData m_FireData;		// Fireアニメーションの読込先
	CAnimationData m_ReloadData;	// Reloadアニメーションの読込先
	CAnimationObject m_AnimObject;		// ボーン行列の計算・描画をまとめたもの

	// 腕のアニメーション状態管理
	enum class ArmAnimState
	{
		Idle,	// 静止ポーズ
		Fire,	// 発射モーション
		Reload,	// リロードモーション
	};
	ArmAnimState m_ArmAnimState = ArmAnimState::Idle;
	float m_ArmAnimTimer = 0.0f;	// 現在のワンショットアニメーションの経過時間
	float m_ReloadPlaySeconds = 0.0f;	// リロードアニメーションを再生しきる時間（秒）。0以下なら、元の速度

	aiAnimation* m_BasePoseAnim = nullptr;
	aiAnimation* m_FireAnim = nullptr;
	aiAnimation* m_ReloadAnim = nullptr;

	// アニメーションの長さ（秒）を求める
	float GetAnimationDurationSeconds(const aiAnimation* anim) const;
};