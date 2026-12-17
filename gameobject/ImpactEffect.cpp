#include "ImpactEffect.h"

#include "Player.h"					// ビルボードをカメラへ正対させるため、Playerのカメラを使う
#include "../system/EffectView.h"		// 今のカメラの情報（タイトル画面には、Player がいない）
#include "../system/CSprite.h"
#include "../system/renderer.h"

#include <array>

// staticメンバ変数の定義
std::unique_ptr<CSprite> ImpactEffect::s_SparkSprite;
std::unique_ptr<CSprite> ImpactEffect::s_SmokeSprite;

namespace
{
	// 当たった物の種類ごとの、火花と煙の色（ImpactSurfaceの並びと同じ順）
	struct SurfaceTint
	{
		Color spark;	// 火花の色
		Color smoke;	// 煙の色
	};

	const SurfaceTint SURFACE_TINTS[] =
	{
		{ Color(1.0f, 0.9f, 0.6f, 1.0f), Color(0.7f, 0.7f, 0.7f, 1.0f) },	// Stage：白〜黄色っぽい火花、灰色の煙
		{ Color(1.0f, 0.55f, 0.15f, 1.0f), Color(0.55f, 0.4f, 0.25f, 1.0f) },	// Wood：オレンジの火花、茶色の煙
		{ Color(1.0f, 0.1f, 0.1f, 1.0f), Color(0.5f, 0.0f, 0.0f, 1.0f) },	// Body：赤い火花、暗い赤の煙
	};
}

void ImpactEffect::Setup(const Vector3& position, const Vector3& normal, ImpactSurface surface)
{
	m_position = position;
	m_normal = normal;
	m_surface = surface;

	// 火花・煙のスプライトが、まだ作られていなければ作る（通常は、シーンの読み込み中に作ってある）
	Preload();
}

void ImpactEffect::Preload()
{
	// 火花・煙のスプライトは全インスタンスで共有するので、最初の1回だけ生成する。
	// ※ CSpriteの既定UVだと、ワールド空間のY(上下)と画像のUV(上下)が食い違って上下反転して貼られるため、
	//   V座標を反転させたUVを明示的に渡す（マズルフラッシュと同じ）
	const std::array<Vector2, 4> flippedUV = { Vector2(0, 1), Vector2(1, 1), Vector2(0, 0), Vector2(1, 0) };
	if (!s_SparkSprite)
	{
		s_SparkSprite = std::make_unique<CSprite>(1, 1, "assets/texture/impact_spark.png", flippedUV);
	}
	if (!s_SmokeSprite)
	{
		s_SmokeSprite = std::make_unique<CSprite>(1, 1, "assets/texture/impact_smoke.png", flippedUV);
	}
}

void ImpactEffect::Initialize()
{
	// Setup()で必要な設定は完了しているため、ここでは特に処理は無い
}

void ImpactEffect::Update(uint64_t delta)
{
	float deltaSeconds = static_cast<float>(delta) / 1000000.0f;

	// 自前のタイマーを進め、一番長い煙の表示時間が過ぎたら自分で破棄する
	m_timer += deltaSeconds;
	if (m_timer >= SMOKE_DURATION)
	{
		Destroy();
	}
}

void ImpactEffect::Draw(uint64_t delta)
{
	// 実描画はDrawLate()で行う（ステージを描いた後に描くため）
	(void)delta;
}

void ImpactEffect::DrawLate(uint64_t delta)
{
	(void)delta;

	if (!s_SparkSprite || !s_SmokeSprite)
	{
		return;
	}

	// 壁にめり込まないよう、着弾位置から法線方向へ少し浮かせた位置を基準にする
	const Vector3 basePos = m_position + m_normal * SURFACE_OFFSET;

	// 当たった物の種類に応じた、火花と煙の色
	const SurfaceTint& tint = SURFACE_TINTS[static_cast<int>(m_surface)];

	// 半透明なので、奥行きの判定はするが書き込みはしない
	// （書き込むと、まだ描かれていない後ろの物がこのエフェクトに隠れて消えてしまう）
	Renderer::SetDepthWriteEnable(false);

	// ---- 煙：通常の半透明合成。法線方向へ漂いながら、大きくなって薄くなる ----
	if (m_timer < SMOKE_DURATION)
	{
		const float t = m_timer / SMOKE_DURATION;	// 0〜1
		const float size = SMOKE_SIZE_START + (SMOKE_SIZE_END - SMOKE_SIZE_START) * t;
		const float alpha = SMOKE_MAX_ALPHA * (1.0f - t);
		const Vector3 pos = basePos + m_normal * (SMOKE_DRIFT * t);

		Renderer::SetBlendState(BS_ALPHABLEND);
		DrawBillboard(*s_SmokeSprite, pos, size, tint.smoke, alpha);
	}

	// ---- 火花：加算合成（明るい部分が背景に足されて光る）。短時間で広がりながら消える ----
	if (m_timer < SPARK_DURATION)
	{
		const float t = m_timer / SPARK_DURATION;	// 0〜1
		const float size = SPARK_SIZE_START + (SPARK_SIZE_END - SPARK_SIZE_START) * t;
		const float alpha = 1.0f - t * t;	// 前半は明るいまま保ち、後半で一気に消える（濃く見せる）

		Renderer::SetBlendState(BS_ADDITIVE);
		DrawBillboard(*s_SparkSprite, basePos, size, tint.spark, alpha);
	}

	// 元の状態（通常の半透明合成・奥行きの書き込みあり）へ戻す
	Renderer::SetBlendState(BS_ALPHABLEND);
	Renderer::SetDepthWriteEnable(true);
}

void ImpactEffect::DrawBillboard(CSprite& sprite, const Vector3& position, float size, const Color& color, float alpha)
{
	EffectView view;
	if (!EffectViewSource::Get(view))
	{
		return;
	}

	// 色と透明度は、マテリアルのDiffuseで変える（頂点シェーダーで頂点色に掛けられる）
	MATERIAL mtrl;
	mtrl.Ambient = Color(0, 0, 0, 0);
	mtrl.Diffuse = Color(color.x, color.y, color.z, alpha);
	mtrl.Emission = Color(0, 0, 0, 0);
	mtrl.Specular = Color(0, 0, 0, 0);
	mtrl.Shiness = 0;
	mtrl.TextureEnable = TRUE;
	sprite.ModifyMtrl(mtrl);

	// 板がカメラに正対する向き（ビルボード）を、カメラの右・上・前ベクトルから直接組む（マズルフラッシュと同じ）
	// 板のX軸=−右、Y軸=上、Z軸（正面）=−前。各軸にsizeを掛けて大きさも決める
	Vector3 fwd = view.forward;
	Vector3 rgt = view.right;
	Vector3 upv = fwd.Cross(rgt);
	upv.Normalize();

	const Vector3 xAxis = -rgt * size;
	const Vector3 yAxis = upv * size;
	const Vector3 zAxis = -fwd * size;

	// 行ベクトル規約：行0=X軸、行1=Y軸、行2=Z軸、行3=位置
	Matrix4x4 mtx = Matrix4x4::Identity;
	mtx._11 = xAxis.x; mtx._12 = xAxis.y; mtx._13 = xAxis.z;
	mtx._21 = yAxis.x; mtx._22 = yAxis.y; mtx._23 = yAxis.z;
	mtx._31 = zAxis.x; mtx._32 = zAxis.y; mtx._33 = zAxis.z;
	mtx._41 = position.x;
	mtx._42 = position.y;
	mtx._43 = position.z;

	sprite.DrawWorld(mtx);
}

void ImpactEffect::Finalize()
{
	// 現時点では解放するリソースは無い（共有スプライトはstaticで、プログラム終了まで保持する）
}
