#include "BloodSplatter.h"

#include "Player.h"
#include "../system/EffectView.h"		// 粒をカメラへ正対させるため、今のカメラを使う（タイトルには Player のカメラが無い。12/9）
#include "../system/CSprite.h"
#include "../system/renderer.h"

#include <algorithm>
#include <random>

// staticメンバ変数の定義
std::unique_ptr<CSprite> BloodSplatter::s_DropletSprite;

void BloodSplatter::Setup(const Vector3& position, const Vector3& normal)
{
	// 粒の初期値をランダムに決める
	static std::mt19937 rng{ std::random_device{}() };
	std::uniform_real_distribution<float> spreadDist(-SPREAD, SPREAD);
	std::uniform_real_distribution<float> speedDist(SPEED_MIN, SPEED_MAX);
	std::uniform_real_distribution<float> sizeDist(DROPLET_SIZE_MIN, DROPLET_SIZE_MAX);
	std::uniform_real_distribution<float> lifeDist(LIFE_MIN, LIFE_MAX);

	for (Droplet& d : m_droplets)
	{
		// 法線に、各軸ランダムなずれを足した向きへ飛ばす（法線を中心にした、円錐状に散る）
		Vector3 dir = normal + Vector3(spreadDist(rng), spreadDist(rng), spreadDist(rng));
		dir.Normalize();

		d.pos = position;
		d.vel = dir * speedDist(rng);
		d.size = sizeDist(rng);
		d.maxLife = lifeDist(rng);
		d.life = d.maxLife;
	}

	// 粒のスプライトが、まだ作られていなければ作る（通常は、シーンの読み込み中に作ってある）
	Preload();
}

void BloodSplatter::Preload()
{
	// 粒のスプライトは全インスタンスで共有するので、最初の1回だけ生成する。
	// ※ CSpriteの既定UVだと上下反転して貼られるため、V座標を反転させたUVを明示的に渡す（ImpactEffectと同じ）
	// ※ 画像は、丸くぼやけた形の、煙の画像を流用している
	if (!s_DropletSprite)
	{
		const std::array<Vector2, 4> flippedUV = { Vector2(0, 1), Vector2(1, 1), Vector2(0, 0), Vector2(1, 0) };
		s_DropletSprite = std::make_unique<CSprite>(1, 1, "assets/texture/impact_smoke.png", flippedUV);
	}
}

void BloodSplatter::Initialize()
{
	// Setup()で必要な設定は完了しているため、ここでは特に処理は無い
}

void BloodSplatter::Update(uint64_t delta)
{
	float deltaSeconds = static_cast<float>(delta) / 1000000.0f;

	bool anyAlive = false;
	for (Droplet& d : m_droplets)
	{
		if (d.life <= 0.0f)
		{
			continue;
		}

		// 重力で下向きに加速しながら、位置を動かす
		d.vel.y -= GRAVITY * deltaSeconds;
		d.pos += d.vel * deltaSeconds;
		d.life -= deltaSeconds;

		if (d.life > 0.0f)
		{
			anyAlive = true;
		}
	}

	// 全部の粒の寿命が尽きたら、自分で破棄する
	if (!anyAlive)
	{
		Destroy();
	}
}

void BloodSplatter::Draw(uint64_t delta)
{
	// 実描画はDrawLate()で行う（ステージを描いた後に描くため）
	(void)delta;
}

void BloodSplatter::DrawLate(uint64_t delta)
{
	(void)delta;

	EffectView view;
	if (!s_DropletSprite || !EffectViewSource::Get(view))
	{
		return;
	}

	// 板がカメラに正対する向き（ビルボード）を、カメラの右・上・前ベクトルから直接組む（ImpactEffectと同じ）
	// 板のX軸=−右、Y軸=上、Z軸（正面）=−前。各軸にsizeを掛けて大きさも決める
	Vector3 fwd = view.forward;
	Vector3 rgt = view.right;
	Vector3 upv = fwd.Cross(rgt);
	upv.Normalize();

	// 半透明なので、奥行きの判定はするが書き込みはしない
	Renderer::SetDepthWriteEnable(false);
	Renderer::SetBlendState(BS_ALPHABLEND);

	for (const Droplet& d : m_droplets)
	{
		if (d.life <= 0.0f)
		{
			continue;
		}

		// 寿命の後半（FADE_RATIO）で、1→0へ透明になる
		const float fade = std::min(1.0f, d.life / (d.maxLife * FADE_RATIO));
		const float alpha = MAX_ALPHA * fade;

		// 色と透明度は、マテリアルのDiffuseで変える（暗い赤）
		MATERIAL mtrl;
		mtrl.Ambient = Color(0, 0, 0, 0);
		mtrl.Diffuse = Color(0.6f, 0.0f, 0.0f, alpha);
		mtrl.Emission = Color(0, 0, 0, 0);
		mtrl.Specular = Color(0, 0, 0, 0);
		mtrl.Shiness = 0;
		mtrl.TextureEnable = TRUE;
		s_DropletSprite->ModifyMtrl(mtrl);

		const Vector3 xAxis = -rgt * d.size;
		const Vector3 yAxis = upv * d.size;
		const Vector3 zAxis = -fwd * d.size;

		// 行ベクトル規約：行0=X軸、行1=Y軸、行2=Z軸、行3=位置
		Matrix4x4 mtx = Matrix4x4::Identity;
		mtx._11 = xAxis.x; mtx._12 = xAxis.y; mtx._13 = xAxis.z;
		mtx._21 = yAxis.x; mtx._22 = yAxis.y; mtx._23 = yAxis.z;
		mtx._31 = zAxis.x; mtx._32 = zAxis.y; mtx._33 = zAxis.z;
		mtx._41 = d.pos.x;
		mtx._42 = d.pos.y;
		mtx._43 = d.pos.z;

		s_DropletSprite->DrawWorld(mtx);
	}

	// 元の状態（奥行きの書き込みあり）へ戻す
	Renderer::SetDepthWriteEnable(true);
}

void BloodSplatter::Finalize()
{
	// 現時点では解放するリソースは無い（共有スプライトはstaticで、プログラム終了まで保持する）
}
