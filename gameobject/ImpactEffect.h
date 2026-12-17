#pragma once

#include	<cstdint>
#include	<memory>

#include	"GameObject.h"

class CSprite;

// 弾が当たった物の種類。火花・煙の色の出し分けに使う
enum class ImpactSurface
{
	Stage,	// 壁・床・天井（コンクリート）
	Wood,	// 的（木）
	Body	// Bot（体）
};

/**
 * @class ImpactEffect
 * @brief 弾が床・壁などに当たった位置に出る、短命のエフェクト（火花と煙）
 * @details
 *   1回の着弾で1つ生成される。着弾位置に、火花と煙の2枚のビルボード（常にカメラの方を向く板）を
 *   時間経過に合わせて動かしながら描き、寿命が尽きたら自分でDestroy()する。
 *   ・火花：着弾の瞬間に光る閃光。加算合成で光らせ、短時間で広がりながら消える
 *   ・煙　：着弾後の余韻。通常の半透明合成で、壁の外向きへ漂いながら大きくなって透明になる
 *   描画はDrawLate()で行う（ステージを描いた後なので、壁との前後判定が効く）。
 */
class ImpactEffect : public GameObject
{
public:
	ImpactEffect() = default;
	~ImpactEffect() override = default;

	// 着弾位置と、当たった面の法線（面から外向き）、当たった物の種類を覚える。生成直後に1回だけ呼ぶ
	// ※ 初回だけ、全インスタンスで共有するスプライト（火花・煙）の読み込みも行う
	void Setup(const Vector3& position, const Vector3& normal, ImpactSurface surface);

	// 全インスタンスで共有するスプライト（火花・煙）を、先に作っておく。何回呼んでも、作るのは最初の1回だけ
	// ※ 最初の着弾の瞬間に、シェーダーのコンパイルと画像の読み込みが走って、画面が一瞬止まるのを防ぐため、
	//   シーンの読み込み中（Player::Initialize）に呼ぶ。Setup()の中でも呼ぶので、呼び忘れても動く
	static void Preload();

	void Initialize() override;
	void Update(uint64_t delta) override;
	void Draw(uint64_t delta) override;		// 中身は空（実描画はDrawLate()）
	void DrawLate(uint64_t delta) override;
	void Finalize() override;

private:
	// 板の向きをカメラへ正対させ、指定の大きさ・位置・色・透明度でスプライトを描く（火花・煙の共通処理）
	void DrawBillboard(CSprite& sprite, const Vector3& position, float size, const Color& color, float alpha);

	Vector3 m_position{ 0.0f, 0.0f, 0.0f };		// 着弾位置
	Vector3 m_normal{ 0.0f, 1.0f, 0.0f };		// 当たった面の法線（面から外向き）
	ImpactSurface m_surface = ImpactSurface::Stage;	// 当たった物の種類（火花・煙の色を決める）
	float   m_timer = 0.0f;						// 生成からの経過時間（秒）

	// ---- 見た目の設定値（仮の値。見ながら調整する）----
	static constexpr float SURFACE_OFFSET     = 0.02f;	// 壁にめり込まないよう、法線方向へ浮かせる量(m)

	static constexpr float SPARK_DURATION     = 0.15f;	// 火花の表示時間(秒)
	static constexpr float SPARK_SIZE_START   = 0.15f;	// 火花の大きさ：最初(m)
	static constexpr float SPARK_SIZE_END     = 0.35f;	// 火花の大きさ：消える時(m)

	static constexpr float SMOKE_DURATION     = 0.5f;	// 煙の表示時間(秒)。エフェクト全体の寿命もこれ
	static constexpr float SMOKE_SIZE_START   = 0.2f;	// 煙の大きさ：最初(m)
	static constexpr float SMOKE_SIZE_END     = 0.6f;	// 煙の大きさ：消える時(m)
	static constexpr float SMOKE_DRIFT        = 0.3f;	// 煙が法線方向へ漂う距離(m)
	static constexpr float SMOKE_MAX_ALPHA    = 0.8f;	// 煙の最大の不透明度（最初の値。0へ向かって薄くなる）

	// 全インスタンスで共有するスプライト。着弾のたびに画像を読み込み直さないよう、最初の1回だけ生成する
	static std::unique_ptr<CSprite> s_SparkSprite;
	static std::unique_ptr<CSprite> s_SmokeSprite;
};
