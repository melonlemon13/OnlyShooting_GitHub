#pragma once

#include <string>
#include "../system/CAnimationMeshBlender.h"
#include "../system/CAnimationData.h"
#include "../system/CAnimationObject.h"
#include "../system/CStaticMesh.h"
#include "../system/CStaticMeshRenderer.h"

// マガジンのモデルと動きに使うファイル（武器ごとに違う）
struct ReloadMagazineFiles
{
	const char* gunModel;			// 「Magazine」の骨を持つ銃のモデル（銃本体と同じファイル）。骨の動きを計算するためだけに読む（描かない）
	const char* modelDirectory;		// モデルの画像などがあるフォルダ
	const char* reloadAnimation;	// 銃本体のリロードの動き（マガジンを抜いて戻す動きが入っている）
	const char* magazineModel;		// マガジンのモデル（*_AdditionalMeshes.fbx。マガジンが、数種類入っている）
	const char* magazineTexture;	// マガジンに貼る画像（銃本体と同じ画像）
	const char* magazineMeshKey;	// 使うマガジンの名前の一部（例："Separated"）。これを含む名前の部品だけを、表示する
	const char* boneName;			// リロードの動きの中で、マガジンの動きを持つ骨の名前（"Magazine"）
};

/**
 *   【このクラスの役割】（項目5：リロード時のマガジン）
 *     銃のモデル（Pistol_01.fbx など）には、「Magazine」の骨はあるが、形（頂点）が無い。
 *     そこで、マガジンの形は、別のファイル（*_AdditionalMeshes.fbx）から読み込み、
 *     リロードの動き（*_Reload.fbx）の中の「Magazine」の骨の動きを、そのまま当てて動かす。
 *
 *     ・Update(progress) に、リロードの進み（0〜1）を渡すと、その時点のマガジンの位置・向きを計算する
 *       進みは、武器が持っているリロードのタイマーから求める（腕のアニメーションと同じ割合）。
 *       リロードが速くなって（撃破ボーナスなど）全体の時間が縮んでも、進みは 0〜1 のままなので、マガジンの動きも、同じ割合で縮む
 *     ・描画は、銃本体と同じワールド行列で、GetRenderer() を ViewModel::DrawGun に渡す（Player が行う）
 *     ・リロードしていない時は、進み 0（リロードの動きの最初のコマ＝マガジンが銃に収まっている位置）
 */
class ReloadMagazine
{
public:
	// モデル・動きの読み込み（武器の LoadModel から、1回だけ呼ぶ）
	void Init(const ReloadMagazineFiles& files);

	// リロードの進み（0〜1。リロードしていない時は 0）から、マガジンの位置・向きを更新する
	void Update(float progress);

	// マガジンの描画用（銃本体と同じワールド行列で描く）
	CStaticMeshRenderer& GetRenderer() { return m_MagazineRenderer; }

private:
	CAnimationMeshBlender m_BoneMesh;	// 銃のモデル（骨の動きを計算するための入れ物。描かない）
	CAnimationData m_ReloadData;		// リロードの動きの読込先
	CAnimationObject m_AnimObject;		// 骨の行列の計算
	aiAnimation* m_ReloadAnim = nullptr;

	CStaticMesh m_MagazineMesh;					// マガジンのモデル
	CStaticMeshRenderer m_MagazineRenderer;		// マガジンの描画
	int m_MagazineSubset = -1;					// 表示するマガジンの部品の番号

	std::string m_BoneName;

	// リロードの動きの最初のコマ（マガジンが銃に収まっている姿勢）での、骨の行列の逆行列
	// ※ 骨の行列には、モデルの座標軸の変換（Blender の Z 上 → Y 上。90度の回転）が含まれる。
	//   一方、マガジンのモデルの頂点は、変換前の座標（銃本体の静的なモデルと同じ）なので、
	//   「今の行列 × 最初のコマの逆行列」で、座標軸の変換を打ち消し、動いた分だけを当てる
	Matrix4x4 m_RestInverse = Matrix4x4::Identity;

	// マガジンのモデルの座標を、銃のモデルの座標へ運ぶ行列（マガジンの骨の、最初のコマでの位置への平行移動）
	// ※ AdditionalMeshes のマガジンは、原点が「Magazine の骨の位置」にあり、銃の原点とは違う（ARで、位置がずれた原因）。
	//   ピストルは、骨の位置が銃の原点と同じなので、単位行列になる
	Matrix4x4 m_AttachMatrix = Matrix4x4::Identity;
};
