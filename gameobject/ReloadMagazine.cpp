#include "ReloadMagazine.h"
#include "../system/CTexture.h"
#include <algorithm>
#include <cassert>
#include <memory>

void ReloadMagazine::Init(const ReloadMagazineFiles& files)
{
	m_BoneName = files.boneName;

	// ---- ① 銃のモデルを読み込む（骨の階層と、骨の初期の姿勢を得るため）----
	// ※ 描画には使わない。Arms と同じ仕組み（CAnimationMeshBlender＋CAnimationData＋CAnimationObject）で、
	//   リロードの動きの、各時点での骨の行列を計算するだけ
	m_BoneMesh.Load(files.gunModel, files.modelDirectory);

	// ---- ② リロードの動きを読み込む ----
	m_ReloadData.LoadAnimation(files.reloadAnimation, "Reload");
	m_ReloadAnim = m_ReloadData.GetAnimation("Reload", 0);
	assert(m_ReloadAnim != nullptr);
	m_BoneMesh.SetCurentAnimation(m_ReloadAnim);

	m_AnimObject.SetAnimationMesh(&m_BoneMesh);
	m_AnimObject.Init();

	// ---- ③ マガジンのモデルを読み込む ----
	m_MagazineMesh.Load(files.magazineModel, files.modelDirectory);

	std::unique_ptr<CTexture> texture = std::make_unique<CTexture>();
	texture->Load(files.magazineTexture);

	m_MagazineRenderer.Init(m_MagazineMesh);
	m_MagazineRenderer.ForceSetDiffuseTexture(0, std::move(texture));

	// ---- ④ 数種類入っているマガジンのうち、使う1つだけを表示する ----
	// ※ 部品の名前に、magazineMeshKey（"Separated" など）が入っているものを探す。
	//   見つからなかった時は、先頭の部品（どちらの銃でも、ファイルの最初が、Separated）を使う
	const int subsetCount = m_MagazineRenderer.GetSubsetCount();
	m_MagazineSubset = m_MagazineRenderer.FindSubsetByMeshName(files.magazineMeshKey);
	if (m_MagazineSubset < 0)
	{
		m_MagazineSubset = 0;
	}
	for (int i = 0; i < subsetCount; ++i)
	{
		m_MagazineRenderer.SetSubsetHidden(i, i != m_MagazineSubset);
	}

	// ---- ⑤ 最初のコマ（マガジンが収まっている姿勢）の、骨の行列の逆行列を控える ----
	m_AnimObject.ResetFrame(0.0f);
	m_AnimObject.Update(0.0f);
	m_RestInverse = m_BoneMesh.GetBoneSkinMatrix(m_BoneName).Invert();

	// マガジンの骨が、最初のコマで、銃のモデルの座標のどこにあるか（骨のオフセット行列の逆行列の、平行移動）
	// ※ 骨のワールド行列 × スキニング行列の逆行列 ＝ オフセット行列の逆行列
	const Matrix4x4 boneToMesh = m_BoneMesh.GetBoneWorldMatrix(m_BoneName) * m_RestInverse;
	m_AttachMatrix = Matrix4x4::CreateTranslation(Vector3::Transform(Vector3::Zero, boneToMesh));

	// 最初は、マガジンが収まっている位置にしておく
	Update(0.0f);
}

void ReloadMagazine::Update(float progress)
{
	if (m_ReloadAnim == nullptr || m_MagazineSubset < 0)
	{
		return;
	}

	// ---- リロードの進み（0〜1）を、動きの中の位置（コマ）に変える ----
	// ※ 動きの全体を、リロードの時間いっぱいに引き延ばして使う（腕の動きと同じ）。
	//   終わりの位置が、動きの長さちょうどだと、ループ処理で先頭に戻るため、わずかに手前で止める
	const float clamped = (std::min)((std::max)(progress, 0.0f), 0.9999f);
	const float frame = clamped * static_cast<float>(m_ReloadAnim->mDuration);

	m_AnimObject.ResetFrame(frame);
	m_AnimObject.Update(0.0f);

	// ---- マガジンの骨の、今の動きを、マガジンの部品に当てる ----
	// ※ 骨の「スキニング用の行列」は、マガジンの形を、動いた後の位置へ運ぶ行列。ただし、座標軸の変換も含むので、
	//   最初のコマの行列の逆行列を後ろに掛けて、動いた分だけにする（最初のコマでは、単位行列になり、動かない）
	// ※ マガジンの形は、原点が骨の位置にあるので、先に、骨の位置へ運んでから（m_AttachMatrix）、動きを当てる
	m_MagazineRenderer.SetSubsetLocalMatrix(m_MagazineSubset, m_AttachMatrix * m_BoneMesh.GetBoneSkinMatrix(m_BoneName) * m_RestInverse);
}
