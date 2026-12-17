#include "BulletAirSpiral.h"

#include "../system/CSprite.h"
#include "../system/EffectView.h"		// 今のカメラの情報（タイトル画面には、Player がいない）
#include "../system/renderer.h"

#include <algorithm>
#include <array>
#include <cmath>

// staticメンバ変数の定義
std::unique_ptr<CSprite> BulletAirSpiral::s_LineSprite;

namespace
{
	constexpr float TWO_PI = 6.2831853f;

	// ---- らせんの形（値は、仮。見て直す）----
	constexpr int   STRAND_COUNT = 2;			// 筋の本数。位相を等間隔にずらして並べる（2本なら 180°）
	constexpr int   SEGMENTS = 24;				// 1本を、何枚の板に分けて描くか。多いほど滑らか（1フレームの描画は STRAND_COUNT × SEGMENTS 枚）
	constexpr float START_BEHIND = 0.10f;		// らせんの始まりは、弾の先端から、何 m 後ろか（弾の胴の上あたり）
	constexpr float LENGTH = 1.5f;				// らせんの長さ（m。始まりから、消えるまで）
	constexpr float RADIUS_START = 0.035f;		// 始まりの半径（m）。弾の半径（8倍で約 2.6cm）より、少し外
	constexpr float RADIUS_END = 0.10f;			// 消える所の半径（m）。後ろへ行くほど、広がる
	constexpr float PITCH = 1.0f;				// 1周で進む長さ（m）。巻きの細かさ。見かけの流れる速さ ＝ PITCH × 回転数
	constexpr float WIDTH = 0.015f;				// 筋の太さ（m）。弾（約 5cm）より細く
	constexpr float MIN_WIDTH_RATIO = 0.0012f;	// 遠くでも見えるよう、太さの下限（カメラからの距離に対する割合）
	constexpr float SEGMENT_OVERLAP = 1.08f;	// 板の長さに掛ける倍率。画像は、両端の約7%が、なめらかに薄くなる。隣の板の、薄くなる部分と、ちょうど重なって、足すと一定になる長さ（1/0.93）。大きいと、重なりが、点々の明るい粒になる（1.3 で確認した）

	// ---- 明るさ・色 ----
	constexpr float ALPHA = 0.35f;				// 弾の近くの明るさ。後ろへ行くほど、0 へ薄くなる
	constexpr bool  USE_ADDITIVE = true;		// true: 加算合成（光って見える。重なる所が明るい）／false: 通常の半透明
	constexpr float HEAD_R = 1.00f, HEAD_G = 1.00f, HEAD_B = 1.00f;	// 弾の近くの色（白）
	constexpr float TAIL_R = 0.65f, TAIL_G = 0.85f, TAIL_B = 1.00f;	// 後ろの色（薄い青）
}

void BulletAirSpiral::Preload()
{
	// ※ CSpriteの既定UVだと、ワールド空間のY(上下)と画像のUV(上下)が食い違って上下反転して貼られるため、
	//   V座標を反転させたUVを明示的に渡す（光の筋・着弾の火花と同じ）
	const std::array<Vector2, 4> flippedUV = { Vector2(0, 1), Vector2(1, 1), Vector2(0, 0), Vector2(1, 0) };
	if (!s_LineSprite)
	{
		s_LineSprite = std::make_unique<CSprite>(1, 1, "assets/texture/tracer_line.png", flippedUV);
	}
}

void BulletAirSpiral::Setup(std::shared_ptr<BulletTrack> track, const Vector3& direction, float spinTurnsPerSecond)
{
	m_Track = std::move(track);
	m_Direction = direction;
	m_SpinSpeed = spinTurnsPerSecond * TWO_PI;
	m_SpinAngle = 0.0f;

	// 画像が、まだ作られていなければ作る（通常は、シーンの読み込み中に作ってある）
	Preload();
}

void BulletAirSpiral::Initialize()
{
	// Setup() で必要な設定は完了している
}

void BulletAirSpiral::Update(uint64_t delta)
{
	// 実弾が消えたら（当たったら）、らせんも消える
	if (!m_Track || m_Track->ended)
	{
		Destroy();
		return;
	}

	// 長さの軸の回りに回す（回りすぎて、値が大きくならないよう、1回転で戻す）
	const float deltaSeconds = static_cast<float>(delta) / 1000000.0f;
	m_SpinAngle = std::fmod(m_SpinAngle + m_SpinSpeed * deltaSeconds, TWO_PI);
}

void BulletAirSpiral::Draw(uint64_t delta)
{
	// 実描画はDrawLate()で行う（ステージを描いた後に描くため）
	(void)delta;
}

void BulletAirSpiral::DrawSegment(const Vector3& center, const Vector3& axis, float length, float width, const Vector3& cameraPos, const Vector3& fallbackSide, float r, float g, float b, float alpha)
{
	// BulletTracer::DrawStreak と、同じ作り（あちらは private で、本編の弾の部品なので、触らずに、ここに持つ）
	if (!s_LineSprite || length <= 0.0f)
	{
		return;
	}

	// 板の「幅の向き」＝筋の向きと、カメラへの向きの、両方に垂直な向き（筋を、どの角度から見ても、細く見える）
	Vector3 toCamera = cameraPos - center;
	Vector3 side = toCamera.Cross(axis);
	if (side.LengthSquared() < 0.000001f)
	{
		side = fallbackSide;	// 筋が、カメラの真正面（真後ろ）を向いている。板の向きが決まらないので、画面の右を使う
	}
	side.Normalize();

	// 板の正面（カメラの方）。行列式が、他のビルボードと同じ向きになるように、X×Yで作る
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

	// 行ベクトル規約：行0＝X軸（長さ）、行1＝Y軸（太さ）、行2＝Z軸（正面）、行3＝位置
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

void BulletAirSpiral::DrawLate(uint64_t delta)
{
	(void)delta;

	EffectView view;
	if (!s_LineSprite || !m_Track || m_Track->ended || !EffectViewSource::Get(view))
	{
		return;
	}

	// 弾の向きに垂直な、2本の基準の向き（BulletModel と同じ作り。回転の向きも同じ）
	const Vector3 forward = m_Direction;
	Vector3 up(0.0f, 1.0f, 0.0f);
	if (std::fabs(forward.y) > 0.99f)
	{
		up = Vector3(1.0f, 0.0f, 0.0f);	// 真上・真下へ飛ぶ時は、別の向きを基準にする
	}
	Vector3 baseY = up - forward * up.Dot(forward);
	baseY.Normalize();
	const Vector3 baseZ = forward.Cross(baseY);	// X×Y＝Z

	const Vector3 headPos = m_Track->headPos;
	const Vector3 cameraPos = view.eye;

	// 半透明（光）なので、奥行きの判定はするが書き込みはしない
	Renderer::SetDepthWriteEnable(false);
	Renderer::SetBlendState(USE_ADDITIVE ? BS_ADDITIVE : BS_ALPHABLEND);

	for (int k = 0; k < STRAND_COUNT; ++k)
	{
		const float strandPhase = TWO_PI * static_cast<float>(k) / static_cast<float>(STRAND_COUNT);

		// u（0〜1）の位置の、らせんの点。
		// 角度 ＝ 弾と同じ回転 − 後ろへの距離に比例した巻き（引くので、模様が、後ろへ流れる向きになる）
		auto pointAt = [&](float u)
		{
			const float along = LENGTH * u;											// らせんの始まりからの距離
			const float radius = RADIUS_START + (RADIUS_END - RADIUS_START) * u;	// 後ろへ、広がる
			const float angle = m_SpinAngle - TWO_PI * along / PITCH + strandPhase;
			const Vector3 axisPos = headPos - forward * (START_BEHIND + along);
			return axisPos + (baseY * std::cos(angle) + baseZ * std::sin(angle)) * radius;
		};

		Vector3 prev = pointAt(0.0f);
		for (int i = 1; i <= SEGMENTS; ++i)
		{
			const float uMid = (static_cast<float>(i) - 0.5f) / static_cast<float>(SEGMENTS);
			const float uEnd = static_cast<float>(i) / static_cast<float>(SEGMENTS);
			const Vector3 next = pointAt(uEnd);

			Vector3 axis = next - prev;
			const float segLength = axis.Length();
			if (segLength > 0.0001f)
			{
				axis /= segLength;

				const Vector3 center = (prev + next) * 0.5f;
				const float distance = (center - cameraPos).Length();
				const float width = (std::max)(WIDTH, distance * MIN_WIDTH_RATIO);

				// 弾の近くは明るく、後ろへ行くほど薄く、色は、白から薄い青へ
				const float fade = 1.0f - uMid;
				const float r = HEAD_R + (TAIL_R - HEAD_R) * uMid;
				const float g = HEAD_G + (TAIL_G - HEAD_G) * uMid;
				const float b = HEAD_B + (TAIL_B - HEAD_B) * uMid;

				DrawSegment(center, axis, segLength * SEGMENT_OVERLAP, width, cameraPos, view.right, r, g, b, ALPHA * fade);
			}
			prev = next;
		}
	}

	// 元の状態（通常の半透明合成・奥行きの書き込みあり）へ戻す
	Renderer::SetBlendState(BS_ALPHABLEND);
	Renderer::SetDepthWriteEnable(true);
}

void BulletAirSpiral::Finalize()
{
	// 現時点では解放するリソースは無い（画像はstaticで、プログラム終了まで保持する）
}
