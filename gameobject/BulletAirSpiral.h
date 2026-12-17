#pragma once

#include	<cstdint>
#include	<memory>

#include	"GameObject.h"
#include	"BulletTrack.h"

class CSprite;

/**
 * @class BulletAirSpiral
 * @brief 弾が、空気をまとっているように見せる、らせんの筋を描くだけのGameObject（12/11。タイトル画面の演出用）
 * @details
 *   ゲーム本編では使わない（タイトルの弾だけ）。弾の3Dモデル（BulletModel）や、光の筋（BulletTracer）とは別の、独立した部品。
 *   ・弾の後ろに、細い筋が2本、二重らせんになって流れる。弾と一緒に飛び、弾と同じ速さで、長さの軸の回りに回る
 *   ・弾の近くは細く、後ろへ行くほど、らせんが広がり、薄くなって消える（ラッパ状）
 *   ・らせんは、剛体として回るので、見かけの模様が、後ろへ流れる（流れる速さ ＝ ピッチ × 回転数）。巻きの向きは、後ろへ流れる向きに合わせてある
 *   ・白〜薄い青の、控えめな明るさ。短い板（光の筋と同じ画像）を、カメラの方へ向けて、細かく並べて描く
 *   ・位置は、実弾（Bullet）と共有する BulletTrack から決める。当たったら、消える
 *   ・形・色・明るさの値は、BulletAirSpiral.cpp の先頭の定数（見て直す）
 *   描画は DrawLate()（ステージを描いた後なので、壁との前後判定が効く）。
 */
class BulletAirSpiral : public GameObject
{
public:
	BulletAirSpiral() = default;
	~BulletAirSpiral() override = default;

	// 筋の画像を、先に作っておく。最初の1発の瞬間に、読み込みで、画面が止まらないようにするため
	// （シーンの読み込み中に、1回呼ぶ。2回目以降は、何もしない）
	static void Preload();

	// 撃った瞬間に1回呼ぶ設定処理
	//   track     … 実弾（Bullet）と共有する、弾の位置の情報
	//   direction … 弾の向き（正規化済み）
	//   spinTurnsPerSecond … らせんが、長さの軸の回りに、1秒に何回転するか。弾の3Dモデルと、同じ値を渡す
	void Setup(std::shared_ptr<BulletTrack> track, const Vector3& direction, float spinTurnsPerSecond);

	void Initialize() override;
	void Update(uint64_t delta) override;
	void Draw(uint64_t delta) override;			// 中身は空（実描画はDrawLate()）
	void DrawLate(uint64_t delta) override;
	void Finalize() override;

private:
	// 筋（細長い板）を1枚描く。axis方向に length の長さ、カメラの方を向いた向きに width の太さ
	static void DrawSegment(const Vector3& center, const Vector3& axis, float length, float width, const Vector3& cameraPos, const Vector3& fallbackSide, float r, float g, float b, float alpha);

	std::shared_ptr<BulletTrack> m_Track;
	Vector3 m_Direction{ 0.0f, 0.0f, 1.0f };
	float m_SpinSpeed = 0.0f;	// 回転の速さ（ラジアン/秒）
	float m_SpinAngle = 0.0f;	// 今の回転の角度（ラジアン）

	// 筋の画像（全インスタンスで共有。最初の1回だけ生成し、プログラム終了まで保持する）
	static std::unique_ptr<CSprite> s_LineSprite;
};
