#include "BulletTracer.h"

#include "Player.h"						// 板をカメラへ向けるため、Playerのカメラを使う
#include "../system/CSprite.h"
#include "../system/FPSCamera.h"		// ADS中のトレーサーが追従するカメラ
#include "../system/GlobalTuning.h"
#include "../system/EffectView.h"			// 今のカメラの情報（タイトル画面には、Player がいない）
#include "../system/renderer.h"

#include <algorithm>
#include <array>
#include <cmath>

// staticメンバ変数の定義
std::unique_ptr<CSprite> BulletTracer::s_GlowSprite;
std::unique_ptr<CSprite> BulletTracer::s_LineSprite;

namespace
{
	// 筋の見た目の割合（長さ・太さは、GlobalTuning。ここは、変えたくなったら、パネルへ出す）
	constexpr float STREAK_ALPHA = 0.95f;		// 筋の明るさ（1本の棒。後ろへ薄く伸ばす尾は、無い）
	constexpr float FLARE_ALPHA = 0.7f;		// 先端の光の点の明るさ（筋より、少し控えめ）
	constexpr float STREAK_WHITE_MIX = 0.30f;	// 筋の色を、白へ近づける割合（熱い芯のように、橙が、少し白っぽくなる）
	constexpr float FLARE_WHITE_MIX = 0.85f;	// 先端の光の玉の色を、白へ近づける割合
	constexpr float MAX_LIFETIME = 8.0f;		// 念のための、寿命の上限（秒。実弾の寿命の最長 5秒より、長く）
	constexpr float DOT_WIDTH_MULTIPLIER = 2.0f;	// 先端の光の点の、最小の大きさ（筋の最小の太さの、何倍か）
}

float BulletTracer::EffectiveLength(const GlobalTuningValues& tune, float deltaSeconds) const
{
	// 1フレームに進む距離より、筋が短いと、フレームごとの「点々」に見える。すき間が出ないよう、少し長めに保つ
	const float step = m_speed * deltaSeconds;
	return (std::max)(tune.tracerLength, step * 1.2f);
}

void BulletTracer::Preload()
{
	// ※ CSpriteの既定UVだと、ワールド空間のY(上下)と画像のUV(上下)が食い違って上下反転して貼られるため、
	//   V座標を反転させたUVを明示的に渡す（着弾の火花・マズルフラッシュと同じ）
	const std::array<Vector2, 4> flippedUV = { Vector2(0, 1), Vector2(1, 1), Vector2(0, 0), Vector2(1, 0) };
	if (!s_GlowSprite)
	{
		s_GlowSprite = std::make_unique<CSprite>(1, 1, "assets/texture/tracer_glow.png", flippedUV);
	}
	if (!s_LineSprite)
	{
		s_LineSprite = std::make_unique<CSprite>(1, 1, "assets/texture/tracer_line.png", flippedUV);
	}
}

void BulletTracer::Setup(const Vector3& origin, const FPSCamera* trackedCamera, float speed, std::shared_ptr<BulletTrack> track)
{
	m_origin = origin;
	m_TrackedCamera = trackedCamera;
	m_speed = speed;
	m_Track = std::move(track);

	// 画像が、まだ作られていなければ作る（通常は、シーンの読み込み中に作ってある）
	Preload();
}

void BulletTracer::Initialize()
{
	// Setup()で必要な設定は完了しているため、ここでは特に処理は無い
}

void BulletTracer::Update(uint64_t delta)
{
	const float deltaSeconds = static_cast<float>(delta) / 1000000.0f;
	const GlobalTuningValues& tune = GlobalTuning::Get();

	m_timer += deltaSeconds;
	if (!m_Track || m_timer >= MAX_LIFETIME)
	{
		Destroy();
		return;
	}

	// 始点から、実弾の位置までの距離
	const Vector3 origin = (m_TrackedCamera != nullptr) ? m_TrackedCamera->GetEyePosition() : m_origin;
	const float headDistance = (m_Track->headPos - origin).Length();

	if (!m_Track->ended)
	{
		// 実弾が飛んでいる間：尾は、先端から、筋の長さだけ後ろ
		m_Tail = (std::max)(0.0f, headDistance - EffectiveLength(tune, deltaSeconds));
	}
	else
	{
		// 実弾が消えた（当たった・空に当たった）：先端は、その位置で止まり、尾が追いついて、筋が消える
		m_Tail += m_speed * deltaSeconds;
		if (m_Tail >= headDistance - 0.01f)
		{
			Destroy();
		}
	}
}

void BulletTracer::Draw(uint64_t delta)
{
	// 実描画はDrawLate()で行う（ステージを描いた後に描くため）
	(void)delta;
}

void BulletTracer::DrawStreak(const Vector3& center, const Vector3& axis, float length, float width, const Vector3& cameraPos, float r, float g, float b, float alpha)
{
	if (!s_LineSprite || length <= 0.0f)
	{
		return;
	}

	// 板の「幅の向き」＝筋の向きと、カメラへの向きの、両方に垂直な向き（筋を、どの角度から見ても、細く見える）
	Vector3 toCamera = cameraPos - center;
	Vector3 side = toCamera.Cross(axis);
	if (side.LengthSquared() < 0.000001f)
	{
		// 筋が、カメラの真正面（または真後ろ）を向いている（ADS中に、視線の向きへ飛ぶ時）。板の向きが決まらないので、画面の右を使う
		EffectView view;
		side = EffectViewSource::Get(view) ? view.right : Vector3(1.0f, 0.0f, 0.0f);
	}
	side.Normalize();

	// 板の正面（カメラの方）。行列式が、他のビルボード（着弾の火花）と同じ向きになるように、X×Yで作る
	Vector3 front = axis.Cross(side);
	front.Normalize();

	// 色と透明度は、マテリアルのDiffuseで変える
	MATERIAL mtrl;
	mtrl.Ambient = Color(0, 0, 0, 0);
	mtrl.Diffuse = Color(r, g, b, alpha);
	mtrl.Emission = Color(0, 0, 0, 0);
	mtrl.Specular = Color(0, 0, 0, 0);
	mtrl.Shiness = 0;
	mtrl.TextureEnable = TRUE;
	s_LineSprite->ModifyMtrl(mtrl);

	// 行ベクトル規約：行0=X軸（長さ）、行1=Y軸（太さ）、行2=Z軸（正面）、行3=位置
	const Vector3 xAxis = axis * length;
	const Vector3 yAxis = side * width;

	Matrix4x4 mtx = Matrix4x4::Identity;
	mtx._11 = xAxis.x; mtx._12 = xAxis.y; mtx._13 = xAxis.z;
	mtx._21 = yAxis.x; mtx._22 = yAxis.y; mtx._23 = yAxis.z;
	mtx._31 = front.x; mtx._32 = front.y; mtx._33 = front.z;
	mtx._41 = center.x;
	mtx._42 = center.y;
	mtx._43 = center.z;

	s_LineSprite->DrawWorld(mtx);
}

// 距離による、見えやすさ（1＝そのまま、0＝見えない）。start を超えると薄くなり始め、end で、完全に消える（なめらかに）
static float DistanceFade(float distance, float start, float end)
{
	if (end <= start)
	{
		return (distance < end) ? 1.0f : 0.0f;	// 幅が無いので、その距離で、急に消える
	}
	const float t = (std::clamp)((distance - start) / (end - start), 0.0f, 1.0f);
	return 1.0f - t * t * (3.0f - 2.0f * t);	// smoothstep の反転
}

void BulletTracer::DrawLate(uint64_t delta)
{
	const float deltaSeconds = static_cast<float>(delta) / 1000000.0f;

	EffectView view;
	if (!s_GlowSprite || !s_LineSprite || !EffectViewSource::Get(view))
	{
		return;
	}
	const GlobalTuningValues& tune = GlobalTuning::Get();

	// 始点：腰撃ちは、発射時の銃口の位置。ADS中(m_TrackedCameraが非nullptr)は、毎フレーム、今のカメラの視点位置。
	// ADS中は、視点位置＝画面の中心（レティクル）なので、リコイルで視点が跳ねても、筋の根元が、常にレティクルの位置にあるように見える
	const Vector3 origin = (m_TrackedCamera != nullptr) ? m_TrackedCamera->GetEyePosition() : m_origin;

	// 筋は、始点から、実弾の今の位置へ向かう線の上に描く。先端＝実弾の位置、尾＝先端から、筋の長さだけ後ろ（Update で計算）
	Vector3 toHead = m_Track->headPos - origin;
	const float headDistance = toHead.Length();
	if (headDistance <= 0.01f)
	{
		return;
	}
	const Vector3 dir = toHead / headDistance;

	const float s1 = headDistance;								// 筋の先端（始点からの距離）
	const float s0 = (std::min)(m_Tail, headDistance);		// 筋の尾（始点からの距離）
	const float length = s1 - s0;
	if (length <= 0.001f)
	{
		return;
	}

	// 色：設定の色を、少し白へ近づけて、熱く光って見せる。先端の光の玉は、さらに白へ近づける
	const float cr = tune.tracerColorR;
	const float cg = tune.tracerColorG;
	const float cb = tune.tracerColorB;
	const float br = cr + (1.0f - cr) * STREAK_WHITE_MIX;
	const float bg = cg + (1.0f - cg) * STREAK_WHITE_MIX;
	const float bb = cb + (1.0f - cb) * STREAK_WHITE_MIX;
	const float fr = cr + (1.0f - cr) * FLARE_WHITE_MIX;
	const float fg = cg + (1.0f - cg) * FLARE_WHITE_MIX;
	const float fb = cb + (1.0f - cb) * FLARE_WHITE_MIX;

	const Vector3 cameraPos = view.eye;

	// 太さ：遠くでは、細すぎて、1ピクセルに満たず、消えて見える。カメラからの距離に比例した、最小の太さを持たせる
	const Vector3 streakCenter = origin + dir * ((s0 + s1) * 0.5f);
	const float streakDistance = (streakCenter - cameraPos).Length();
	const float streakWidth = (std::max)(tune.tracerWidth, streakDistance * tune.tracerMinWidthRatio);
	const float headCameraDistance = ((origin + dir * s1) - cameraPos).Length();
	const float flareSize = (std::max)(tune.tracerHeadSize, headCameraDistance * tune.tracerMinWidthRatio * DOT_WIDTH_MULTIPLIER);

	// 遠くでは、薄くして、消す（空に撃った時に、筋が、遠くまでずっと残らないように）。実弾は、消さずに、そのまま飛んでいる
	const float streakFade = DistanceFade(streakDistance, tune.tracerFadeStart, tune.tracerFadeEnd);
	const float flareFade = DistanceFade(headCameraDistance, tune.tracerFadeStart, tune.tracerFadeEnd);
	if (streakFade <= 0.0f && flareFade <= 0.0f)
	{
		return;
	}

	// 半透明（光）なので、奥行きの判定はするが書き込みはしない。加算合成で、背景に足して光らせる
	Renderer::SetDepthWriteEnable(false);
	Renderer::SetBlendState(BS_ADDITIVE);

	// 筋：1本の明るい棒（後ろへ、薄く伸びる尾は、描かない）
	if (streakFade > 0.0f)
	{
		DrawStreak(streakCenter, dir, length, streakWidth, cameraPos, br, bg, bb, STREAK_ALPHA * tune.tracerBrightness * streakFade);
	}

	// 先端の光の点（カメラの方を向く丸い板）。実弾が飛んでいる間だけ（当たったら、すぐ消える）
	if (!m_Track->ended && tune.tracerHeadSize > 0.0f && flareFade > 0.0f)
	{
		const Vector3 fwd = view.forward;
		const Vector3 rgt = view.right;
		Vector3 upv = fwd.Cross(rgt);
		upv.Normalize();

		MATERIAL mtrl;
		mtrl.Ambient = Color(0, 0, 0, 0);
		mtrl.Diffuse = Color(fr, fg, fb, FLARE_ALPHA * tune.tracerBrightness * flareFade);
		mtrl.Emission = Color(0, 0, 0, 0);
		mtrl.Specular = Color(0, 0, 0, 0);
		mtrl.Shiness = 0;
		mtrl.TextureEnable = TRUE;
		s_GlowSprite->ModifyMtrl(mtrl);

		const float size = flareSize;
		const Vector3 xAxis = -rgt * size;
		const Vector3 yAxis = upv * size;
		const Vector3 zAxis = -fwd * size;
		const Vector3 pos = origin + dir * s1;

		Matrix4x4 mtx = Matrix4x4::Identity;
		mtx._11 = xAxis.x; mtx._12 = xAxis.y; mtx._13 = xAxis.z;
		mtx._21 = yAxis.x; mtx._22 = yAxis.y; mtx._23 = yAxis.z;
		mtx._31 = zAxis.x; mtx._32 = zAxis.y; mtx._33 = zAxis.z;
		mtx._41 = pos.x;
		mtx._42 = pos.y;
		mtx._43 = pos.z;
		s_GlowSprite->DrawWorld(mtx);
	}

	// 元の状態（通常の半透明合成・奥行きの書き込みあり）へ戻す
	Renderer::SetBlendState(BS_ALPHABLEND);
	Renderer::SetDepthWriteEnable(true);
}

void BulletTracer::Finalize()
{
	// 現時点では解放するリソースは無い（共有スプライトはstaticで、プログラム終了まで保持する）
}
