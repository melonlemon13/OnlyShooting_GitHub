#pragma once

#include "transform.h"
#include "CStaticMesh.h"
#include "AssimpPerse.h"
#include "CAnimationData.h"
#include "CTreeNode.h"	
#include "renderer.h"
#include "BoneCombMatrix.h"
#include "CStaticMeshRenderer.h"
#include "utility.h"

class CAnimationMesh : public CStaticMesh
{
protected:
	// ボーン辞書
	// ※実際にスキニングに使う「本物のボーン」だけを持つ（Load()時にAssimpのボーン一覧から作る）
	//   root/spine/camera/ctrl_*などの制御・補助ノードはここには入れない
	std::unordered_map<std::string, BONE> m_BoneDictionary{};	// 20240714 DX化

	// カレントのアニメーションデータ
	aiAnimation* m_CurrentAnimation{};

	// assimp ノード名ツリー（親子関係がわかる）
	// ※制御ノード（root/spine/cameraなど）も含めた、モデル内の全ノードの階層構造
	CTreeNode<std::string>	m_AssimpNodeNameTree{};

	// レンダラ
	CStaticMeshRenderer m_StaticMeshRenderer{};

	// ローカルポーズ生成
	void BuildLocalPoseMap(
		const aiAnimation* animationdata,
		float CurrentFrame,
		std::unordered_map<std::string, SRTQ>& localposemap);

public:
	void SetCurentAnimation(aiAnimation* currentanimation);

	void Load(std::string filename, std::string texturedirectory = "");

	// 階層構造を考慮したボーンコンビネーション行列を更新
	// ※localposeを追加：制御ノード（root/spine/cameraなど）も含めた全ノード分の
	//   ローカル変形情報を渡すことで、m_BoneDictionaryに登録されていない
	//   （＝スキニングに使わない）ノードでも、子ボーンへ正しく行列を伝播できるようにする。
	//   これにより、UpdateBoneMatrix内でm_BoneDictionary[名前]（operator[]）を使う必要がなくなり、
	//   制御ノードが誤って辞書に登録されてしまう不具合を防ぐ。
	void UpdateBoneMatrix(
		CTreeNode<std::string>* ptree,
		Matrix4x4 matrix,
		const std::unordered_map<std::string, SRTQ>& localpose);		// 20240714 DX化	

	// アニメーションの更新
	void Update(BoneCombMatrix& bonecombarray, float CurrentFrame);

	// 描画
	void Draw();

	// 動作確認用：マテリアルインデックスを指定して、ディフューズテクスチャを強制的に差し替える
	void ForceSetDiffuseTexture(unsigned int materialIndex, std::unique_ptr<CTexture> texture)
	{
		m_StaticMeshRenderer.ForceSetDiffuseTexture(materialIndex, std::move(texture));
	}

	// 指定したボーンの現在のワールド行列（メッシュ自身のローカル空間内での位置・向き）を取得する
	// ※Update()呼び出し後の状態を返す。見つからない場合は単位行列を返す
	// ※銃などのアイテムをボーンに追従させる時に使う（例："hand_item_r"）
	Matrix4x4 GetBoneWorldMatrix(const std::string& boneName) const
	{
		auto it = m_BoneDictionary.find(boneName);
		if (it == m_BoneDictionary.end())
		{
			return Matrix4x4::Identity;
		}
		// ※修正：Matrix（スキニング用、バインドポーズの逆行列が混ざっている）ではなく、
		//   WorldMatrix（OffsetMatrixを含まない、実際の位置・向きを表す行列）を返すようにした。
		//   Matrixのままだと、原点から離れた位置にあるボーンへの追従計算が壊れる
		//   （renderer.hのBONE::WorldMatrixのコメント参照）。
		return it->second.WorldMatrix;
	}

	// 指定したボーンの、スキニング用の行列（OffsetMatrix込み）を取得する（11/24 追加）
	// ※ 銃のマガジンのように、「ボーンに付いていない別のモデル」を、そのボーンの動きに合わせて動かす時に使う。
	//   モデルの頂点（ボーンの初期の姿勢での座標）に、この行列を掛けると、今の動きの位置・向きになる。
	//   GetBoneWorldMatrix は、ボーン自身の位置を表す行列で、用途が違う（アタッチ用）
	// ※ Update()呼び出し後の状態を返す。見つからない場合は単位行列を返す
	Matrix4x4 GetBoneSkinMatrix(const std::string& boneName) const
	{
		auto it = m_BoneDictionary.find(boneName);
		if (it == m_BoneDictionary.end())
		{
			return Matrix4x4::Identity;
		}
		return it->second.Matrix;
	}
};