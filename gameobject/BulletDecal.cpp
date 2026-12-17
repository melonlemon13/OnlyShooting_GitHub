#include "BulletDecal.h"

#include "../system/CSprite.h"
#include "../system/renderer.h"

#include <array>
#include <cmath>
#include <random>

// staticメンバ変数の定義
std::unique_ptr<CSprite> BulletDecal::s_DecalSprite;

void BulletDecal::Setup(const Vector3& position, const Vector3& normal)
{
	m_position = position;
	m_normal = normal;

	// 壁の面の中での回転角を、0〜360度のランダムな値で1回だけ決める（毎フレーム変わるわけではない）
	static std::mt19937 rng{ std::random_device{}() };
	std::uniform_real_distribution<float> angleDist(0.0f, PI * 2.0f);
	m_roll = angleDist(rng);

	// 弾痕のスプライトが、まだ作られていなければ作る（通常は、シーンの読み込み中に作ってある）
	Preload();
}

void BulletDecal::Preload()
{
	// 弾痕のスプライトは全インスタンスで共有するので、最初の1回だけ生成する。
	// ※ CSpriteの既定UVだと上下反転して貼られるため、V座標を反転させたUVを明示的に渡す（ImpactEffectと同じ）
	if (!s_DecalSprite)
	{
		const std::array<Vector2, 4> flippedUV = { Vector2(0, 1), Vector2(1, 1), Vector2(0, 0), Vector2(1, 0) };
		s_DecalSprite = std::make_unique<CSprite>(1, 1, "assets/texture/bullet_decal.png", flippedUV);
	}
}

void BulletDecal::Initialize()
{
	// Setup()で必要な設定は完了しているため、ここでは特に処理は無い
}

void BulletDecal::Update(uint64_t delta)
{
	float deltaSeconds = static_cast<float>(delta) / 1000000.0f;

	// 自前のタイマーを進め、寿命が過ぎたら自分で破棄する
	m_timer += deltaSeconds;
	if (m_timer >= LIFETIME)
	{
		Destroy();
	}
}

void BulletDecal::Draw(uint64_t delta)
{
	// 実描画はDrawLate()で行う（ステージを描いた後に描くため）
	(void)delta;
}

void BulletDecal::DrawLate(uint64_t delta)
{
	(void)delta;

	if (!s_DecalSprite)
	{
		return;
	}

	// ---- 透明度：寿命の最後のFADE_TIMEの間だけ、1→0へ薄くなる ----
	const float remaining = LIFETIME - m_timer;
	float fade = remaining / FADE_TIME;
	if (fade > 1.0f)
	{
		fade = 1.0f;
	}
	if (fade < 0.0f)
	{
		fade = 0.0f;
	}
	const float alpha = MAX_ALPHA * fade;

	MATERIAL mtrl;
	mtrl.Ambient = Color(0, 0, 0, 0);
	mtrl.Diffuse = Color(DECAL_BRIGHTNESS, DECAL_BRIGHTNESS, DECAL_BRIGHTNESS, alpha);	// 画像の色にDECAL_BRIGHTNESSを掛ける（透明度は今まで通り）
	mtrl.Emission = Color(0, 0, 0, 0);
	mtrl.Specular = Color(0, 0, 0, 0);
	mtrl.Shiness = 0;
	mtrl.TextureEnable = TRUE;
	s_DecalSprite->ModifyMtrl(mtrl);

	// ---- 板の向きを、壁の面に沿わせて組む ----
	// 法線nに垂直な向きTを1つ選ぶ（nが真上/真下に近い時は、基準の向きを変えて外積が0にならないようにする）
	const Vector3 n = m_normal;
	const Vector3 ref = (fabsf(n.y) < 0.99f) ? Vector3(0.0f, 1.0f, 0.0f) : Vector3(1.0f, 0.0f, 0.0f);
	Vector3 t = ref.Cross(n);
	t.Normalize();
	const Vector3 b = n.Cross(t);	// 面の中で、tに直交するもう1つの向き

	// 面の中でm_rollだけ回した、板のX軸・Y軸（Z軸は法線＝面から外向き）。各軸にサイズを掛けて大きさも決める
	const float c = cosf(m_roll);
	const float s = sinf(m_roll);
	const Vector3 xAxis = (t * c + b * s) * DECAL_SIZE;
	const Vector3 yAxis = (b * c - t * s) * DECAL_SIZE;
	const Vector3 zAxis = n * DECAL_SIZE;

	// 壁にめり込まないよう、法線方向へ少し浮かせる
	const Vector3 pos = m_position + n * SURFACE_OFFSET;

	// 行ベクトル規約：行0=X軸、行1=Y軸、行2=Z軸、行3=位置
	Matrix4x4 mtx = Matrix4x4::Identity;
	mtx._11 = xAxis.x; mtx._12 = xAxis.y; mtx._13 = xAxis.z;
	mtx._21 = yAxis.x; mtx._22 = yAxis.y; mtx._23 = yAxis.z;
	mtx._31 = zAxis.x; mtx._32 = zAxis.y; mtx._33 = zAxis.z;
	mtx._41 = pos.x;
	mtx._42 = pos.y;
	mtx._43 = pos.z;

	// 半透明なので、奥行きの判定はするが書き込みはしない（書き込むと、後ろの物が弾痕に隠れて消えてしまう）
	Renderer::SetDepthWriteEnable(false);
	Renderer::SetBlendState(BS_ALPHABLEND);
	s_DecalSprite->DrawWorld(mtx);

	// 元の状態（奥行きの書き込みあり）へ戻す
	Renderer::SetDepthWriteEnable(true);
}

void BulletDecal::Finalize()
{
	// 現時点では解放するリソースは無い（共有スプライトはstaticで、プログラム終了まで保持する）
}
