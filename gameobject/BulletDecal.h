#pragma once

#include	<cstdint>
#include	<memory>

#include	"GameObject.h"

class CSprite;

/**
 * @class BulletDecal
 * @brief 弾が床・壁などに当たった位置に貼り付いて残る、焦げ跡（弾痕）
 * @details
 *   1回の着弾で1つ生成される。着弾位置に、壁の面に沿って寝かせた板を1枚描く。
 *   ・ImpactEffect（火花・煙）はカメラの方を向く板だが、弾痕は壁の面に貼り付く板（カメラの向きに関係しない）
 *   ・貼る時に、壁の面の中で板をランダムな角度に回す（同じ形が並んで見えないようにするため）。角度は貼った時に1回だけ決める
 *   ・一定時間表示した後、最後の数秒でゆっくり透明になって消え、自分でDestroy()する
 *   描画はDrawLate()で行う（ステージを描いた後なので、壁との前後判定が効く）。
 */
class BulletDecal : public GameObject
{
public:
	BulletDecal() = default;
	~BulletDecal() override = default;

	// 着弾位置と、当たった面の法線（面から外向き）を覚え、板の回転角をランダムに決める。生成直後に1回だけ呼ぶ
	// ※ 初回だけ、全インスタンスで共有するスプライト（弾痕の画像）の読み込みも行う
	void Setup(const Vector3& position, const Vector3& normal);

	// 全インスタンスで共有するスプライト（弾痕）を、先に作っておく。何回呼んでも、作るのは最初の1回だけ
	// ※ 最初の着弾の瞬間に、シェーダーのコンパイルと画像の読み込みが走って、画面が一瞬止まるのを防ぐため、
	//   シーンの読み込み中（Player::Initialize）に呼ぶ。Setup()の中でも呼ぶので、呼び忘れても動く
	static void Preload();

	void Initialize() override;
	void Update(uint64_t delta) override;
	void Draw(uint64_t delta) override;		// 中身は空（実描画はDrawLate()）
	void DrawLate(uint64_t delta) override;
	void Finalize() override;

private:
	Vector3 m_position{ 0.0f, 0.0f, 0.0f };		// 着弾位置
	Vector3 m_normal{ 0.0f, 1.0f, 0.0f };		// 当たった面の法線（面から外向き）
	float   m_roll = 0.0f;						// 壁の面の中での板の回転角（ラジアン）。貼った時に1回だけ決める
	float   m_timer = 0.0f;						// 生成からの経過時間（秒）

	// ---- 見た目の設定値（仮の値。見ながら調整する）----
	static constexpr float SURFACE_OFFSET = 0.01f;	// 壁と重なってちらつかないよう、法線方向へ浮かせる量(m)
	static constexpr float DECAL_SIZE     = 0.15f;	// 弾痕の大きさ（板の一辺・m）
	static constexpr float LIFETIME       = 5.0f;	// 弾痕が残る時間（秒）
	static constexpr float FADE_TIME      = 2.0f;	// 消える前、透明になっていく時間（秒）。寿命の最後のこの間で薄くなる
	static constexpr float MAX_ALPHA      = 0.9f;	// 弾痕の最大の不透明度
	static constexpr float DECAL_BRIGHTNESS = 0.0f;	// 画像に掛ける明るさ（0.0=真っ黒、1.0=画像そのままの色）

	// 全インスタンスで共有するスプライト。着弾のたびに画像を読み込み直さないよう、最初の1回だけ生成する
	static std::unique_ptr<CSprite> s_DecalSprite;
};
