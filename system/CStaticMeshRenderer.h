#pragma once

#include	"CStaticMesh.h"
#include	"CMeshRenderer.h"
#include	"CTexture.h"
#include    "CMaterial.h"

class CStaticMeshRenderer : public CMeshRenderer 
{
	std::vector<SUBSET> m_Subsets;
	std::vector<std::unique_ptr<CTexture>> m_DiffuseTextures;
	std::vector<std::unique_ptr<CMaterial>> m_Materiales;
	std::vector<bool> m_SubsetHidden;
	std::vector<Matrix4x4> m_SubsetLocal;	// サブセットごとの追加ローカル行列（既定は単位）。スライド等の部品を個別に動かす用

	// サブセット描画の共通処理。baseWorld != nullptr の時だけ、サブセットごとに (ローカル * baseWorld) を世界行列にセットする
	void DrawSubsets(const Matrix4x4* baseWorld);

public:
	void Init(CStaticMesh& mesh);
	void Draw();							// 従来通り（世界行列は呼び出し側が事前にセットしておく）
	void Draw(const Matrix4x4& world);		// サブセットごとに (ローカル * world) を世界行列にセットして描画する

	// 動作確認用：マテリアルインデックスを指定して、ディフューズテクスチャを強制的に差し替える
	// ※fbxに埋め込まれたテクスチャパスが壊れている場合の回避策
	void ForceSetDiffuseTexture(unsigned int materialIndex, std::unique_ptr<CTexture> texture)
	{
		if (materialIndex >= m_DiffuseTextures.size() || materialIndex >= m_Materiales.size())
		{
			return;
		}
		m_DiffuseTextures[materialIndex] = std::move(texture);
		m_Materiales[materialIndex]->SetTextureEnable(true);
	}

	// 動作確認用：全マテリアルのディフューズ色を強制的に差し替える
	// ※ fbxにマテリアル色やテクスチャが無く、真っ黒になってしまうモデルの暫定対応
	//   （正式なテクスチャが用意できたら ForceSetDiffuseTexture に置き換える）
	void ForceSetDiffuseColorAll(const DirectX::XMFLOAT4& color)
	{
		for (auto& material : m_Materiales)
		{
			if (material)
			{
				material->SetDiffuse(color);
				material->Update();		// ※ SetDiffuse単体ではcbufferに反映されないため必須
			}
		}
	}

	// 指定したサブセットを描画しないようにする
	// ※ スコープのガラス部分など、覗いた先を見せたい部分に穴を開けるために使う
	void HideSubset(unsigned int subsetIndex)
	{
		if (subsetIndex >= m_SubsetHidden.size())
		{
			return;
		}
		m_SubsetHidden[subsetIndex] = true;
	}

	// サブセット数を取得する（動作確認用：どのサブセットを隠すか探すため）
	int GetSubsetCount() const { return static_cast<int>(m_Subsets.size()); }

	// 指定サブセットの表示/非表示を切り替える（HideSubsetと違い戻せる）
	void SetSubsetHidden(int subsetIndex, bool hidden)
	{
		if (subsetIndex < 0 || subsetIndex >= static_cast<int>(m_SubsetHidden.size()))
		{
			return;
		}
		m_SubsetHidden[subsetIndex] = hidden;
	}

	// 指定サブセットのマテリアル名を取得する（動作確認用）
	const char* GetSubsetMaterialName(int subsetIndex) const
	{
		if (subsetIndex < 0 || subsetIndex >= static_cast<int>(m_Subsets.size()))
		{
			return "";
		}
		return m_Subsets[subsetIndex].MtrlName.c_str();
	}

	// 指定サブセットのメッシュノード名（fbxの部品名）を取得する
	const char* GetSubsetMeshName(int subsetIndex) const
	{
		if (subsetIndex < 0 || subsetIndex >= static_cast<int>(m_Subsets.size()))
		{
			return "";
		}
		return m_Subsets[subsetIndex].MeshName.c_str();
	}

	// 指定サブセットの頂点数を取得する（動作確認用：どれが大きい部品＝スライド等か当たりを付ける）
	unsigned int GetSubsetVertexNum(int subsetIndex) const
	{
		if (subsetIndex < 0 || subsetIndex >= static_cast<int>(m_Subsets.size()))
		{
			return 0;
		}
		return m_Subsets[subsetIndex].VertexNum;
	}

	// メッシュノード名（部分一致）でサブセット番号を探す。見つからなければ -1
	// ※ アセットによって "Slide" だったり "Slide_Mesh" だったりするので部分一致にしている
	int FindSubsetByMeshName(const char* meshName) const
	{
		for (int i = 0; i < static_cast<int>(m_Subsets.size()); ++i)
		{
			if (m_Subsets[i].MeshName.find(meshName) != std::string::npos)
			{
				return i;
			}
		}
		return -1;
	}

	// サブセットごとの追加ローカル行列を設定する（既定は単位＝影響なし）。
	// ※ スライドの後退など、モデル内の特定部品だけを動かすのに使う。Draw(world) 経由の時だけ効く
	void SetSubsetLocalMatrix(int subsetIndex, const Matrix4x4& local)
	{
		if (subsetIndex < 0 || subsetIndex >= static_cast<int>(m_SubsetLocal.size()))
		{
			return;
		}
		m_SubsetLocal[subsetIndex] = local;
	}
};
