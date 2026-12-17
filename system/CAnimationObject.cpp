#include	"CAnimationObject.h"

void CAnimationObject::Init()
{
	// ボーンコンビネーション行列初期化
	m_BoneCombMatrix.Create();							// 20240723 
}

void CAnimationObject::Update(float dt) 
{
	// アニメーションメッシュ更新（小数のフレーム位置をそのまま渡し、キーの間を補間させる）
	m_AnimMesh->Update(m_BoneCombMatrix, m_CurrentFrame);
	m_CurrentFrame+=dt;
}

void CAnimationObject::BlendUpdate(float dt)
{
	// アニメーションメッシュ更新（小数のフレーム位置をそのまま渡し、キーの間を補間させる）
	m_AnimMesh->UpdateBlended(m_BoneCombMatrix, m_CurrentFrame);

	m_CurrentFrame += dt;
}

void CAnimationObject::BlendUpdateAt(float fromFrame, float toFrame)
{
	// メッシュに設定してある from・to・割合で、別々の再生位置の姿勢を混ぜる
	m_AnimMesh->UpdateBlended(m_BoneCombMatrix, fromFrame, toFrame);
}

void CAnimationObject::BlendUpdateAt(float fromFrame, float toFrame, float overlayFrame)
{
	// メッシュに設定してある from・to・割合と、重ねる動き・その割合で、姿勢を混ぜる
	m_AnimMesh->UpdateBlended(m_BoneCombMatrix, fromFrame, toFrame, overlayFrame);
}

void CAnimationObject::UpdateFromPoseAndAnimation(const CAnimationMeshBlender::LocalPose& basePose, const aiAnimation* animation, float frame, float rate)
{
	m_AnimMesh->UpdateFromPoseAndAnimation(m_BoneCombMatrix, basePose, animation, frame, rate);
}


void CAnimationObject::Draw()
{
	// ボーンコンビネーションを定数バッファへ反映させる
	m_BoneCombMatrix.Update();

	// 定数バッファGPUへセット
	m_BoneCombMatrix.SetGPU();

	// メッシュ描画
	m_AnimMesh->Draw();
}

