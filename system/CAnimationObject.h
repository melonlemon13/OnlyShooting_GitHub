#pragma once
#include	"commontypes.h"
#include	"BoneCombMatrix.h"
#include	"CAnimationMeshBlender.h"

class CAnimationObject
{
	// ボーンコンビネーション行列用定数バッファ内容
	BoneCombMatrix m_BoneCombMatrix{};							// 20240723

	// アニメーションメッシュ
	CAnimationMeshBlender*	m_AnimMesh = nullptr;

	// 現在フレーム
	float m_CurrentFrame = 0;
public:
	void Init();
	void Update(float dt);
	void BlendUpdate(float dt);

	// from と to を、それぞれ指定した再生位置で混ぜて、このインスタンスのボーン行列を計算する（11/30 追加）
	// ※ 再生位置は、呼ぶ側が持つ（このインスタンスの m_CurrentFrame は、使わない・進めない）。
	//   混ぜる動きと割合は、先に、メッシュ（CAnimationMeshBlender）へ設定しておく
	void BlendUpdateAt(float fromFrame, float toFrame);

	// 上に加えて、メッシュに設定してある「重ねる動き」を、指定した再生位置で混ぜる（11/30 追加。敵の被弾の反応）
	void BlendUpdateAt(float fromFrame, float toFrame, float overlayFrame);

	// 保存しておいた姿勢と、動き（animation の frame の姿勢）を、割合で混ぜて、このインスタンスのボーン行列を計算する（12/1 追加。敵の倒れる動き）
	void UpdateFromPoseAndAnimation(const CAnimationMeshBlender::LocalPose& basePose, const aiAnimation* animation, float frame, float rate);
	void Draw();
	void SetAnimationMesh(CAnimationMeshBlender* animmesh) { m_AnimMesh = animmesh; }

	// フレーム位置を指定した値に固定し直す（0を指定すると静止ポーズに戻せる）
	void ResetFrame(float frame = 0.0f) { m_CurrentFrame = frame; }
};

