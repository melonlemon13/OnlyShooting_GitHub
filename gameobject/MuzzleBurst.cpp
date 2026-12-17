#include "MuzzleBurst.h"

#include "../system/CSprite.h"
#include "../system/EffectView.h"		// 今のカメラの情報（タイトル画面には、Player がいない）
#include "../system/renderer.h"

#include <algorithm>
#include <array>
#include <cmath>

// staticメンバ変数の定義
std::unique_ptr<CSprite> MuzzleBurst::s_FlashSprites[MuzzleBurst::FLASH_STAGE_COUNT];
std::unique_ptr<CSprite> MuzzleBurst::s_SmokeSprite;

namespace
{
	// ---- 閃光（値は、仮。見て直す）----
	constexpr float FLASH_DURATION = 0.12f;		// 閃光が消えるまでの時間（秒。スローモーションの間は、実時間で、この 1/倍率）
	constexpr float FLASH_SIZE = 0.60f;			// 閃光の最大の大きさ（m。板の一辺）。消えるまでに、半分まで縮む

	// ---- 煙 ----
	constexpr int   PUFF_COUNT = 3;				// 煙の塊の数
	constexpr float SMOKE_DURATION = 1.6f;		// 煙が消えるまでの時間（秒）
	constexpr float SMOKE_SIZE_START = 0.18f;	// 煙の最初の大きさ（m）
	constexpr float SMOKE_SIZE_END = 1.00f;		// 煙の最後の大きさ（m）。後ろへ行くほど（時間が経つほど）、広がる
	constexpr float SMOKE_ALPHA = 0.45f;		// 煙の最初の濃さ。消えるまでに、0 へ薄くなる
	constexpr float SMOKE_DRIFT_SPEED = 1.2f;	// 煙が、弾の向きへ流れる、最初の速さ（m/秒）。だんだん遅くなる
	constexpr float SMOKE_RISE_SPEED = 0.15f;	// 煙が、上へ昇る速さ（m/秒）

	// 塊ごとの違い（弾の向きへのずれ・横のずれ・回転・大きさの倍率）。乱数は使わず、決まった値にする（毎回、同じ見た目）
	struct PuffParam
	{
		float forward;		// 出る点から、弾の向きへ、何 m ずれるか
		float sideways;		// 横（画面の右）へ、何 m ずれるか
		float roll;			// 板の回転（ラジアン）。同じ画像の繰り返しに見えないように
		float sizeScale;	// 大きさの倍率
		float delay;		// 出始めの遅れ（秒）
	};
	constexpr PuffParam PUFFS[PUFF_COUNT] =
	{
		{ 0.05f,  0.00f, 0.4f, 1.00f, 0.00f },
		{ 0.30f,  0.06f, 2.1f, 0.80f, 0.06f },
		{ 0.15f, -0.07f, 4.0f, 0.70f, 0.12f },
	};

	constexpr float SMOKE_R = 0.92f, SMOKE_G = 0.92f, SMOKE_B = 0.95f;	// 煙の色（明るい灰色）

	// 緩急：出だしが速く、終わりがゆっくり
	float EaseOut(float t)
	{
		t = (std::clamp)(t, 0.0f, 1.0f);
		return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
	}
}

void MuzzleBurst::Preload()
{
	// ※ CSpriteの既定UVだと、ワールド空間のY(上下)と画像のUV(上下)が食い違って上下反転して貼られるため、
	//   V座標を反転させたUVを明示的に渡す（マズルフラッシュ・着弾の煙と同じ）
	const std::array<Vector2, 4> flippedUV = { Vector2(0, 1), Vector2(1, 1), Vector2(0, 0), Vector2(1, 0) };
	static const char* const FLASH_TEXTURES[FLASH_STAGE_COUNT] =
	{
		"assets/texture/muzzle_flash_1.png",	// オレンジ
		"assets/texture/muzzle_flash_2.png",	// 中間
		"assets/texture/muzzle_flash_3.png",	// 白
	};
	for (int i = 0; i < FLASH_STAGE_COUNT; ++i)
	{
		if (!s_FlashSprites[i])
		{
			s_FlashSprites[i] = std::make_unique<CSprite>(1, 1, FLASH_TEXTURES[i], flippedUV);
		}
	}
	if (!s_SmokeSprite)
	{
		// ※ 煙の画像は、着弾の煙（impact_smoke.png）だと、色が暗い灰色で、粒の集まりのようで、灰色の壁の前では見えなかった。
		//   マズルフラッシュの白い画像（煙の塊の形）を、煙に使う
		s_SmokeSprite = std::make_unique<CSprite>(1, 1, "assets/texture/muzzle_flash_3.png", flippedUV);
	}
}

void MuzzleBurst::Setup(const Vector3& origin, const Vector3& direction)
{
	m_Origin = origin;
	m_Direction = direction;
	m_Age = 0.0f;

	// 画像が、まだ作られていなければ作る（通常は、シーンの読み込み中に作ってある）
	Preload();
}

void MuzzleBurst::Initialize()
{
	// Setup() で必要な設定は完了している
}

void MuzzleBurst::Update(uint64_t delta)
{
	m_Age += static_cast<float>(delta) / 1000000.0f;

	// 最後の煙の塊が消えたら、自分も消える
	if (m_Age >= SMOKE_DURATION + PUFFS[PUFF_COUNT - 1].delay)
	{
		Destroy();
	}
}

void MuzzleBurst::Draw(uint64_t delta)
{
	// 実描画はDrawLate()で行う（ステージを描いた後に描くため）
	(void)delta;
}

void MuzzleBurst::DrawLate(uint64_t delta)
{
	(void)delta;

	EffectView view;
	if (!s_SmokeSprite || !s_FlashSprites[0] || !EffectViewSource::Get(view))
	{
		return;
	}

	// 板がカメラに正対する向き（ビルボード）。右・上・前ベクトルから直接組む（マズルフラッシュと同じ）
	const Vector3 fwd = view.forward;
	const Vector3 rgt = view.right;
	Vector3 upv = fwd.Cross(rgt);
	upv.Normalize();

	// 板を1枚描く（roll は、画面の中での回転）。行ベクトル規約：行0=X軸、行1=Y軸、行2=Z軸、行3=位置
	auto drawBillboard = [&](CSprite& sprite, const Vector3& pos, float size, float roll, float r, float g, float b, float alpha)
	{
		const float c = std::cos(roll);
		const float s = std::sin(roll);
		const Vector3 xAxis = (-rgt * c + upv * s) * size;
		const Vector3 yAxis = (upv * c + rgt * s) * size;
		const Vector3 zAxis = -fwd * size;

		MATERIAL mtrl;
		mtrl.Ambient = Color(0, 0, 0, 0);
		mtrl.Diffuse = Color(r, g, b, alpha);
		mtrl.Emission = Color(0, 0, 0, 0);
		mtrl.Specular = Color(0, 0, 0, 0);
		mtrl.Shiness = 0;
		mtrl.TextureEnable = TRUE;
		sprite.ModifyMtrl(mtrl);

		Matrix4x4 mtx = Matrix4x4::Identity;
		mtx._11 = xAxis.x; mtx._12 = xAxis.y; mtx._13 = xAxis.z;
		mtx._21 = yAxis.x; mtx._22 = yAxis.y; mtx._23 = yAxis.z;
		mtx._31 = zAxis.x; mtx._32 = zAxis.y; mtx._33 = zAxis.z;
		mtx._41 = pos.x;
		mtx._42 = pos.y;
		mtx._43 = pos.z;
		sprite.DrawWorld(mtx);
	};

	// 半透明なので、奥行きの判定はするが書き込みはしない
	Renderer::SetDepthWriteEnable(false);
	Renderer::SetBlendState(BS_ALPHABLEND);

	// ---- 煙（奥の物を、先に描く：カメラから遠い順）----
	// 塊は少数なので、毎フレーム、遠い順に並べる
	std::array<int, PUFF_COUNT> order{};
	std::array<Vector3, PUFF_COUNT> positions{};
	std::array<float, PUFF_COUNT> progress{};
	for (int i = 0; i < PUFF_COUNT; ++i)
	{
		order[i] = i;
		const PuffParam& p = PUFFS[i];
		const float age = m_Age - p.delay;
		progress[i] = (std::clamp)(age / SMOKE_DURATION, 0.0f, 1.0f);
		const float t = (std::max)(age, 0.0f);
		// 弾の向きへ流れる。だんだん遅くなる（距離 ＝ v0 × T × (1 − (1 − t/T)^2) ／ 2 ほど）
		const float drift = SMOKE_DRIFT_SPEED * SMOKE_DURATION * 0.5f * (1.0f - (1.0f - progress[i]) * (1.0f - progress[i]));
		positions[i] = m_Origin
			+ m_Direction * (p.forward + drift)
			+ rgt * p.sideways
			+ Vector3(0.0f, SMOKE_RISE_SPEED * t, 0.0f);
	}
	std::sort(order.begin(), order.end(), [&](int a, int b)
		{
			return (positions[a] - view.eye).LengthSquared() > (positions[b] - view.eye).LengthSquared();
		});
	for (const int i : order)
	{
		const PuffParam& p = PUFFS[i];
		if (m_Age < p.delay || progress[i] >= 1.0f)
		{
			continue;
		}
		const float grow = EaseOut(progress[i]);
		const float size = (SMOKE_SIZE_START + (SMOKE_SIZE_END - SMOKE_SIZE_START) * grow) * p.sizeScale;
		const float alpha = SMOKE_ALPHA * (1.0f - progress[i]);
		drawBillboard(*s_SmokeSprite, positions[i], size, p.roll, SMOKE_R, SMOKE_G, SMOKE_B, alpha);
	}

	// ---- 閃光（煙より手前に、上に重ねる）----
	if (m_Age < FLASH_DURATION)
	{
		// 使う画像を、時間で切り替える（オレンジ → 中間 → 白）。本編のマズルフラッシュと同じ
		const float flashProgress = (std::clamp)(m_Age / FLASH_DURATION, 0.0f, 1.0f);
		const int stage = (std::min)(static_cast<int>(flashProgress * FLASH_STAGE_COUNT), FLASH_STAGE_COUNT - 1);
		if (s_FlashSprites[stage])
		{
			// 発砲の直後が最大。消えるまでに、半分まで縮み、終わり際に薄くなる
			const float size = FLASH_SIZE * (1.0f - 0.5f * flashProgress);
			const float alpha = 1.0f - flashProgress * flashProgress;
			drawBillboard(*s_FlashSprites[stage], m_Origin, size, 0.0f, 1.0f, 1.0f, 1.0f, alpha);
		}
	}

	// 元の状態（通常の半透明合成・奥行きの書き込みあり）へ戻す
	Renderer::SetBlendState(BS_ALPHABLEND);
	Renderer::SetDepthWriteEnable(true);
}

void MuzzleBurst::Finalize()
{
	// 現時点では解放するリソースは無い（画像はstaticで、プログラム終了まで保持する）
}
