#pragma once

#include	<cstdint>
#include	<memory>

#include	"GameObject.h"
#include	"BulletTrack.h"
#include	"../system/CStaticMesh.h"
#include	"../system/CStaticMeshRenderer.h"

/**
 * @class BulletModel
 * @brief 実弾の3Dモデル（弾頭）を描くだけのGameObject（12/11。タイトル画面の演出用）
 * @details
 *   ゲーム本編の弾（Bullet）は、モデルを描かず、見える弾は、光の筋（BulletTracer）だけ。
 *   タイトル画面では、弾をゆっくり飛ばして、カメラで追うので、光の筋だけでは「実弾らしさ」が出ない。そこで、弾のモデルも描く。
 *   ・モデルは、assets/model/bullet/Projectiles.fbx の中の、とがった弾頭（メッシュ名 "Cylinder.007"。長さ約 2.2cm。元の単位は cm）
 *   ・実物の大きさでは、画面で数ピクセルにしかならないので、拡大して描く（Setup の scale。実物の何倍か）
 *   ・位置・向きは、実弾（Bullet）と共有する BulletTrack から決める。先端が、弾の位置（headPos）。当たったら、消える
 *   ・描画は、照明の影響を受けないシェーダー（的と同じ）。モデルの画像（Projectiles_Albedo.png）の色で描く
 */
class BulletModel : public GameObject
{
public:
	BulletModel() = default;
	~BulletModel() override = default;

	// モデルとシェーダーを、先に作っておく。最初の1発の瞬間に、読み込みで、画面が止まらないようにするため
	// （シーンの読み込み中に、1回呼ぶ。2回目以降は、何もしない）
	static void Preload();

	// 撃った瞬間に1回呼ぶ設定処理
	//   track     … 実弾（Bullet）と共有する、弾の位置の情報
	//   direction … 弾の向き（正規化済み）。モデルの長さの向き（先端）が、この向きになる
	//   scale     … 実物の何倍の大きさで描くか
	//   spinTurnsPerSecond … 長さの軸の回りに、1秒に何回転するか（12/11 追加。0 なら回らない）。
	//                        真後ろから見ると、底面しか見えないので、回すと、弾らしく見える
	void Setup(std::shared_ptr<BulletTrack> track, const Vector3& direction, float scale, float spinTurnsPerSecond);

	void Initialize() override;
	void Update(uint64_t delta) override;
	void Draw(uint64_t delta) override;
	void Finalize() override;

private:
	std::shared_ptr<BulletTrack> m_Track;
	Vector3 m_Direction{ 0.0f, 0.0f, 1.0f };
	float m_Scale = 1.0f;
	float m_SpinSpeed = 0.0f;	// 回転の速さ（ラジアン/秒）
	float m_SpinAngle = 0.0f;	// 今の回転の角度（ラジアン）

	// モデル（全インスタンスで共有。最初の1回だけ読み込み、プログラム終了まで保持する）
	static CStaticMesh s_Mesh;
	static CStaticMeshRenderer s_Renderer;
};
