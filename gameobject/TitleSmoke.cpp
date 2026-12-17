#include "TitleSmoke.h"

#include "../system/CSprite.h"
#include "../system/EffectView.h"		// 今のカメラの情報（タイトル画面には、Player がいない）
#include "../system/renderer.h"
#include "../Application.h"

#include <DirectXMath.h>
#include <algorithm>
#include <array>
#include <cmath>

// staticメンバ変数の定義
std::unique_ptr<CSprite> TitleSmoke::s_Sprite;

namespace
{
	// ---- 値は、仮。見て直す ----
	constexpr int   PUFF_COUNT = 26;				// 煙の塊の数
	constexpr float DEPTH_NEAR = 1.5f;				// 一番手前の塊の、カメラからの距離（m）。カメラの描き始め（1m）より遠くする
	constexpr float DEPTH_FAR = 2.8f;				// 一番奥の塊の、距離（m）
	constexpr float PUFF_SIZE_MIN = 0.30f;				// 大きさ（画面の高さに対する割合）
	constexpr float PUFF_SIZE_MAX = 0.75f;
	constexpr float SPEED_FAR = 0.040f;				// 流れる速さ（画面の幅／秒）。奥は遅く、手前は速い
	constexpr float SPEED_NEAR = 0.110f;
	constexpr float ALPHA_MIN = 0.22f;				// 濃さ。何枚も重なるので、1枚は薄くする
	constexpr float ALPHA_MAX = 0.40f;
	constexpr float ROLL_SPEED_MAX = 0.12f;			// 回る速さの最大（ラジアン／秒）
	constexpr float SWAY_HEIGHT = 0.025f;			// 上下のゆれの幅（画面の高さに対する割合）
	constexpr float SWAY_PERIOD = 7.0f;				// ゆれの周期（秒）
	constexpr float FADE_SECONDS = 2.0f;			// 出始めてから、本来の濃さになるまで
	constexpr float SMOKE_R = 0.86f, SMOKE_G = 0.87f, SMOKE_B = 0.90f;	// 煙の色（少し青みの灰色）

	// カメラの縦の視野角（Camera::Draw と同じ値。画面の端の位置を求めるのに使う）
	constexpr float FIELD_OF_VIEW = DirectX::XMConvertToRadians(45.0f);

	// 番号から、0〜1 のばらけた値を作る。乱数は使わず、毎回、同じ見た目にする
	float Scatter(int index, float step)
	{
		const float v = (static_cast<float>(index) + 0.5f) * step;
		return v - std::floor(v);
	}

	float Lerp(float a, float b, float t)
	{
		return a + (b - a) * t;
	}
}

void TitleSmoke::Preload()
{
	if (!s_Sprite)
	{
		// ※ CSpriteの既定UVだと上下反転して貼られるため、V座標を反転させたUVを渡す（MuzzleBurst と同じ）
		const std::array<Vector2, 4> flippedUV = { Vector2(0, 1), Vector2(1, 1), Vector2(0, 0), Vector2(1, 0) };
		s_Sprite = std::make_unique<CSprite>(1, 1, "assets/texture/muzzle_flash_3.png", flippedUV);
	}
}

void TitleSmoke::Initialize()
{
	Preload();

	m_Puffs.clear();
	for (int i = 0; i < PUFF_COUNT; ++i)
	{
		// 番号の順に、奥から手前へ並べる（そのまま、描く順番になる）
		const float nearness = static_cast<float>(i) / static_cast<float>(PUFF_COUNT - 1);
		Puff p;
		p.depth = Lerp(DEPTH_FAR, DEPTH_NEAR, nearness);
		p.size = Lerp(PUFF_SIZE_MIN, PUFF_SIZE_MAX, Scatter(i, 0.7548777f));
		p.startX = Scatter(i, 0.6180340f);
		p.height = Scatter(i, 0.4142136f);
		p.speed = Lerp(SPEED_FAR, SPEED_NEAR, nearness);
		p.roll = Scatter(i, 0.3819660f) * DirectX::XM_2PI;
		p.rollSpeed = (Scatter(i, 0.2360680f) * 2.0f - 1.0f) * ROLL_SPEED_MAX;
		p.alpha = Lerp(ALPHA_MIN, ALPHA_MAX, Scatter(i, 0.5698403f));
		p.swayPhase = Scatter(i, 0.8191725f) * DirectX::XM_2PI;
		m_Puffs.push_back(p);
	}
}

void TitleSmoke::Update(uint64_t delta)
{
	if (m_Started)
	{
		m_Time += static_cast<float>(delta) / 1000000.0f;
	}
}

void TitleSmoke::Draw(uint64_t delta)
{
	// 実描画はDrawLate()で行う（ステージを描いた後に描くため）
	(void)delta;
}

void TitleSmoke::DrawLate(uint64_t delta)
{
	(void)delta;

	EffectView view;
	if (!m_Started || !s_Sprite || !EffectViewSource::Get(view))
	{
		return;
	}

	const Vector3 fwd = view.forward;
	const Vector3 rgt = view.right;
	Vector3 upv = fwd.Cross(rgt);
	upv.Normalize();

	const float aspect = static_cast<float>(Application::GetWidth()) / static_cast<float>(Application::GetHeight());
	const float fade = (std::min)(1.0f, m_Time / FADE_SECONDS);
	const float tanHalf = std::tan(FIELD_OF_VIEW * 0.5f);

	// 半透明なので、奥行きの判定はするが書き込みはしない
	Renderer::SetDepthWriteEnable(false);
	Renderer::SetBlendState(BS_ALPHABLEND);

	for (const Puff& p : m_Puffs)
	{
		// その距離での、画面の高さと幅（m）
		const float screenHeight = 2.0f * p.depth * tanHalf;
		const float screenWidth = screenHeight * aspect;
		const float size = p.size * screenHeight;

		// 横の位置：塊が画面の外へ出切ってから、反対の端の外へ戻す（途中で、急に現れたり消えたりしない）
		const float margin = size * 0.5f / screenWidth;			// 塊の半分の幅（画面の幅に対する割合）
		const float travel = 1.0f + margin * 2.0f;				// 端から端まで流れる幅
		const float x = std::fmod(p.startX * travel + p.speed * m_Time, travel) - margin;
		const float sway = std::sin(m_Time * DirectX::XM_2PI / SWAY_PERIOD + p.swayPhase) * SWAY_HEIGHT;
		const float y = p.height + sway;

		const Vector3 pos = view.eye + fwd * p.depth
			+ rgt * ((x - 0.5f) * screenWidth)
			+ upv * ((y - 0.5f) * screenHeight);

		// カメラの方を向く板。行ベクトル規約：行0=X軸、行1=Y軸、行2=Z軸、行3=位置
		const float roll = p.roll + p.rollSpeed * m_Time;
		const float c = std::cos(roll);
		const float s = std::sin(roll);
		const Vector3 xAxis = (-rgt * c + upv * s) * size;
		const Vector3 yAxis = (upv * c + rgt * s) * size;
		const Vector3 zAxis = -fwd * size;

		MATERIAL mtrl;
		mtrl.Ambient = Color(0, 0, 0, 0);
		mtrl.Diffuse = Color(SMOKE_R, SMOKE_G, SMOKE_B, p.alpha * fade);
		mtrl.Emission = Color(0, 0, 0, 0);
		mtrl.Specular = Color(0, 0, 0, 0);
		mtrl.Shiness = 0;
		mtrl.TextureEnable = TRUE;
		s_Sprite->ModifyMtrl(mtrl);

		Matrix4x4 mtx = Matrix4x4::Identity;
		mtx._11 = xAxis.x; mtx._12 = xAxis.y; mtx._13 = xAxis.z;
		mtx._21 = yAxis.x; mtx._22 = yAxis.y; mtx._23 = yAxis.z;
		mtx._31 = zAxis.x; mtx._32 = zAxis.y; mtx._33 = zAxis.z;
		mtx._41 = pos.x;
		mtx._42 = pos.y;
		mtx._43 = pos.z;
		s_Sprite->DrawWorld(mtx);
	}

	Renderer::SetDepthWriteEnable(true);
}

void TitleSmoke::Finalize()
{
	// 解放するリソースは無い（画像はstaticで、プログラム終了まで保持する）
}
