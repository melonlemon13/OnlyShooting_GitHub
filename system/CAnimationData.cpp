#include	<cassert>
#include	<iostream>
#include	"CAnimationData.h"
#include	<assimp/config.h>

const aiScene* CAnimationData::LoadAnimation(const std::string filename, const std::string name)
{
	// FBXの「ピボット」を、ノードに分けて残さない設定にする（FBX の回転の中心・前回転を、ボーンの動きへ、まとめて焼き込む）。
	// ※ 本作のアニメーションの計算は、「ボーンごとの動き（位置・回転）が、そのボーン自身の名前のチャンネルに、全部入っている」前提。
	//   assimp 6.0.2 は、標準では、回転を「ボーン名_$AssimpFbx$_Rotation」という別のノードに分けて持つため、
	//   位置と前回転が失われて、敵（Mixamo のモデル）の体がつぶれた（Release だけで起きた）。
	//   この設定なら、5.2.5・6.0.2 の両方で、ボーンの位置が一致することを確かめてある（敵・腕のどちらも）
	// ※ メッシュ側（AssimpPerse.cpp）と、同じ設定にそろえること（ノード階層とチャンネルの名前が、合わなくなるため）
	m_importer.SetPropertyBool(AI_CONFIG_IMPORT_FBX_PRESERVE_PIVOTS, false);

	// シーン情報を構築
	m_Animation[name] = m_importer.ReadFile(
		filename.c_str(),
		aiProcess_ConvertToLeftHanded);
	assert(m_Animation[name]);

	if (m_Animation[name] == nullptr) {
		std::cout << " animation load error " << filename  << " " << m_importer.GetErrorString();
	}

	return m_Animation[name];
}

// 指定した名前のアニメーションデータを取得する
aiAnimation* CAnimationData::GetAnimation(const char* name, int idx) {

	aiAnimation* animation = m_Animation[name]->mAnimations[idx];

	return animation;
}
