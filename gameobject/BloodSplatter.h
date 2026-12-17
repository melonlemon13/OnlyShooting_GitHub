#pragma once

#include	<array>
#include	<cstdint>
#include	<memory>

#include	"GameObject.h"

class CSprite;

/**
 * @class BloodSplatter
 * @brief 弾が敵に当たった位置から、血の粒が飛び散る短命のエフェクト
 * @details
 *   1回の命中で1つ生成される。命中位置から、面の外向き（法線）を中心に、少しランダムにずらした向きへ、
 *   小さな赤い粒を何個か飛ばす。粒は重力で落ちながら、後半で透明になって消える。
 *   全ての粒の寿命が尽きたら、自分でDestroy()する。
 *   ・粒は、ImpactEffect（火花・煙）と同じく、カメラの方を向く板（ビルボード）で描く
 *   ・描画はDrawLate()で行う（ステージを描いた後なので、壁との前後判定が効く）
 */
class BloodSplatter : public GameObject
{
public:
	BloodSplatter() = default;
	~BloodSplatter() override = default;

	// 命中位置と、当たった面の法線（面から外向き）を受け取り、粒の初期値をランダムに決める。生成直後に1回だけ呼ぶ
	// ※ 初回だけ、全インスタンスで共有するスプライト（粒の画像）の読み込みも行う
	void Setup(const Vector3& position, const Vector3& normal);

	// 全インスタンスで共有するスプライト（粒）を、先に作っておく。何回呼んでも、作るのは最初の1回だけ
	// ※ 最初の着弾の瞬間に、シェーダーのコンパイルと画像の読み込みが走って、画面が一瞬止まるのを防ぐため、
	//   シーンの読み込み中（Player::Initialize）に呼ぶ。Setup()の中でも呼ぶので、呼び忘れても動く
	static void Preload();

	void Initialize() override;
	void Update(uint64_t delta) override;
	void Draw(uint64_t delta) override;		// 中身は空（実描画はDrawLate()）
	void DrawLate(uint64_t delta) override;
	void Finalize() override;

private:
	// 血の粒1つ分の情報
	struct Droplet
	{
		Vector3 pos{ 0.0f, 0.0f, 0.0f };	// 現在の位置
		Vector3 vel{ 0.0f, 0.0f, 0.0f };	// 現在の速度(m/s)
		float   life = 0.0f;				// 残りの寿命（秒）
		float   maxLife = 1.0f;				// 最初の寿命（秒）。透明になる割合の計算に使う
		float   size = 0.05f;				// 粒の大きさ(m)
	};

	// ---- 見た目の設定値（仮の値。見ながら調整する）----
	static constexpr int   DROPLET_COUNT   = 10;		// 1回の命中で飛ばす粒の数
	static constexpr float SPREAD          = 0.7f;		// 法線からのばらつき（大きいほど、広く散る）
	static constexpr float SPEED_MIN       = 1.5f;		// 粒の初速：最小(m/s)
	static constexpr float SPEED_MAX       = 4.0f;		// 粒の初速：最大(m/s)
	static constexpr float DROPLET_SIZE_MIN        = 0.03f;		// 粒の大きさ：最小(m)
	static constexpr float DROPLET_SIZE_MAX        = 0.06f;		// 粒の大きさ：最大(m)
	static constexpr float LIFE_MIN        = 0.3f;		// 粒の寿命：最短（秒）
	static constexpr float LIFE_MAX        = 0.6f;		// 粒の寿命：最長（秒）
	static constexpr float GRAVITY         = 9.8f;		// 重力加速度(m/s^2)
	static constexpr float MAX_ALPHA       = 0.9f;		// 粒の最大の不透明度
	static constexpr float FADE_RATIO      = 0.5f;		// 寿命の後半（この割合）で、透明になっていく

	std::array<Droplet, DROPLET_COUNT> m_droplets;

	// 全インスタンスで共有するスプライト。命中のたびに画像を読み込み直さないよう、最初の1回だけ生成する
	static std::unique_ptr<CSprite> s_DropletSprite;
};
