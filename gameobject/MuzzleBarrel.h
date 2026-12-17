#pragma once

#include	<cstdint>
#include	<memory>

#include	"GameObject.h"
#include	"../system/CStaticMesh.h"
#include	"../system/CStaticMeshRenderer.h"

/**
 * @class MuzzleBarrel
 * @brief 画面の左下に見えるライフルの銃口を描くGameObject（12/11。タイトル画面の演出用）
 * @details
 *   タイトルでは、弾が、何も無い空中から現れて見えないように、弾が出る点に、銃口を置く。
 *   ・モデルは、ゲーム本編と同じライフル（assets/model/viewmodel/gun/Rifle_01.fbx。単位は cm）の全体。切り取りはしない
 *     （カメラが、銃口の後ろ 2.5m にいるので、銃の本体は、カメラの後ろ・画面の外にあり、映らない。カメラを、銃口に近づけたり、大きく動かす時は、本体が映らないか確かめる）
 *   ・弾（BulletModel）と同じ倍率で拡大して描く（実物の大きさでは、画面で数ピクセルにしかならないため）
 *   ・銃口の先端が、弾が出る点。向きは、弾の向き。弾の先端は、銃口の先端から出始める
 *   ・一人称の画面（画面の左下に、銃口が見える）に使う
 *   ・発砲の反動（12/11）：Fire() を呼ぶと、銃口が、後ろ（カメラの方）へ引かれ、先が上へはね上がり、ゆっくり戻る。画面（カメラ）は揺らさない
 *   ・消すのは、呼び出し側（TitleScene が、横のカメラへ切り替える時に、Destroy() する）
 *   ・描画は、照明の影響を受けないシェーダー（弾・的と同じ。モデルの画像の色で描く）
 */
class MuzzleBarrel : public GameObject
{
public:
	MuzzleBarrel() = default;
	~MuzzleBarrel() override = default;

	// モデル・画像・シェーダーを、先に作っておく。最初の1発の瞬間に、読み込みで、画面が止まらないようにするため
	// （シーンの読み込み中に、1回呼ぶ。2回目以降は、何もしない）
	static void Preload();

	// 撃った瞬間に1回呼ぶ設定処理
	//   origin    … 弾が出る点（銃口の先端が、ここに来る）
	//   direction … 弾の向き（正規化済み）。銃口が、この向きを向く
	//   scale     … 実物の何倍の大きさで描くか
	void Setup(const Vector3& origin, const Vector3& direction, float scale);

	// 発砲の反動を始める（撃った瞬間に1回呼ぶ。反動の途中で、もう1回呼ぶと、最初からやり直す）
	void Fire();

	void Initialize() override;
	void Update(uint64_t delta) override;
	void Draw(uint64_t delta) override;
	void Finalize() override;

private:
	Vector3 m_Origin{ 0.0f, 0.0f, 0.0f };
	Vector3 m_Direction{ 0.0f, 0.0f, 1.0f };
	float m_Scale = 1.0f;
	float m_RecoilTime = -1.0f;		// 発砲してからの時間（秒。スローモーションの倍率が掛かる）。負の値は、反動なし

	// モデル（全インスタンスで共有。最初の1回だけ読み込み、プログラム終了まで保持する）
	static CStaticMesh s_Mesh;
	static CStaticMeshRenderer s_Renderer;
};
