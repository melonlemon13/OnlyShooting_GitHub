#include "CStaticMeshRenderer.h"
#include "renderer.h"	// Renderer::SetWorldMatrix（サブセットごとの世界行列差し替え用）

void CStaticMeshRenderer::Init(CStaticMesh& mesh)
{
	// 頂点バッファとインデックスバッファを生成
	CMeshRenderer::Init(mesh);

	// サブセット情報取得
	m_Subsets = mesh.GetSubsets();

	// diffuseテクスチャ情報取得
	m_DiffuseTextures = mesh.GetDiffuseTextures();

	// マテリアル情報取得	
	std::vector<MATERIAL> materials;
	materials = mesh.GetMaterials();

	// マテリアル数分ループしてマテリアルデータを生成
	for (int i = 0; i < materials.size(); i++)
	{
		// マテリアルオブジェクト生成
		std::unique_ptr<CMaterial> m = std::make_unique<CMaterial>();

		// マテリアル情報をセット
		m->Create(materials[i]);

		// マテリアルオブジェクトを配列に追加
		m_Materiales.push_back(std::move(m));
	}

	// サブセット非表示フラグを、全て表示(false)の状態で用意する
	m_SubsetHidden.assign(m_Subsets.size(), false);

	// サブセットごとの追加ローカル行列を、全て単位行列（＝影響なし）で用意する
	m_SubsetLocal.assign(m_Subsets.size(), Matrix4x4::Identity);
}

void CStaticMeshRenderer::Draw()
{
	DrawSubsets(nullptr);
}

void CStaticMeshRenderer::Draw(const Matrix4x4& world)
{
	DrawSubsets(&world);
}

void CStaticMeshRenderer::DrawSubsets(const Matrix4x4* baseWorld)
{
	// インデックスバッファ・頂点バッファをセット
	BeforeDraw();

	// マテリアル数分ループ
	for (int i = 0; i < m_Subsets.size(); i++)
	{
		// 非表示に設定されたサブセットは描画しない(穴を開けて奥を見せたい部分に使う)
		if (m_SubsetHidden[i])
		{
			continue;
		}

		// baseWorld が渡された時だけ、サブセットごとに (ローカル * baseWorld) を世界行列にセットする
		// ※ ローカルが単位行列のサブセットは (単位 * world) = world なので従来と同じ結果になる
		if (baseWorld != nullptr)
		{
			Matrix4x4 w = m_SubsetLocal[i] * (*baseWorld);
			Renderer::SetWorldMatrix(&w);
		}

		// マテリアルをセット(サブセット情報の中にあるマテリアルインデックを使用する)
		m_Materiales[m_Subsets[i].MaterialIdx]->SetGPU();

		if (m_Materiales[m_Subsets[i].MaterialIdx]->isDiffuseTextureEnable())
		{
			m_DiffuseTextures[m_Subsets[i].MaterialIdx]->SetGPU();
		}

		// サブセットの描画
		DrawSubset(
			m_Subsets[i].IndexNum,							// 描画するインデックス数
			m_Subsets[i].IndexBase,							// 最初のインデックスバッファの位置
			m_Subsets[i].VertexBase);						// 頂点バッファの最初から使用
	}
}
