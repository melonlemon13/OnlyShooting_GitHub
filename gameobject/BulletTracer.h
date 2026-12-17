#pragma once

#include	<cstdint>
#include	<memory>

#include	"GameObject.h"
#include	"BulletTrack.h"

class FPSCamera;
class CSprite;
struct BulletTrack;

/**
 * @class BulletTracer
 * @brief 弾道（光の筋）を表示するためだけのGameObject。実弾（Bullet）とは完全に独立している
 * @details
 *   撃った瞬間にPistol::TryFire()・AssaultRifle::TryFire()がBulletと同時に1つ生成する。
 *   【実弾を追う（11/20）】筋の先端は、実弾（Bullet）の今の位置（BulletTrack）。壁・的・Botに当たったら、当たった位置で止まり、
 *   尾が先端に追いついて、筋が消える。当たらない弾（空に撃った時など）は、空の当たり判定（StageCollider::SetSkyDome）に当たって消える。
 *   【見た目（11/20 に作り直した）】
 *   ・短い光の筋が、弾の速さで、銃口から飛んでいく（以前は、銃口から、固定の長さの線が伸びるだけだった）
 *   ・筋は、1本の明るい棒（後ろへ、ぼんやり光が伸びない）。先端の光の玉は、初期値では、なし（パネルで足せる）
 *   ・全部、加算合成の板（カメラの方を向く）で描く。光って見え、陰影は付かない
 *   ・ステージ・的・Botの奥は、奥行きの判定で隠れる（壁に当たった先は、見えない）
 *   ・長さ・太さ・先端の光の大きさ・最大距離・飛ぶ速さの倍率・色は、GlobalTuning（調整パネルの「全体 - 弾道」）
 *   ※ 以前はBullet::Draw()の中に持っていたため、弾が壁や敵に当たって消えるとトレーサーも一緒に消えてしまっていた。
 *     独立させることで、着弾に関係なく最後まで飛ぶ。
 *   描画はDrawLate()で行う（ステージを描いた後なので、壁との前後判定が効く）。
 */
class BulletTracer : public GameObject
{
public:
	BulletTracer() = default;
	~BulletTracer() override = default;

	// 光の画像（スプライト）を先に作っておく。最初の1発の瞬間に、画像の読み込みで、画面が止まらないようにするため
	// （シーンの読み込み中に、1回呼ぶ。2回目以降は、何もしない）
	static void Preload();

	// 撃った瞬間に1回呼ぶ設定処理
	//   origin        … 光の筋の始点（腰撃ちは銃口の見た目の位置、ADS中は視点位置）。筋は、ここから、実弾の位置へ向かう線の上に描く
	//   trackedCamera … ADS時のみ非nullptr。非nullptrなら、発射時の固定の始点ではなく、毎フレーム、このカメラの視点位置を始点にする
	//                   （レティクル＝画面中心と、筋の根元を、常に一致させるため）
	//   speed         … 筋が先端に追いつく速さ（m/秒）。実弾が消えた後の、尾の速さ。武器の弾速を渡す
	//   track         … 実弾（Bullet）と共有する、弾の位置の情報
	void Setup(const Vector3& origin, const FPSCamera* trackedCamera, float speed, std::shared_ptr<BulletTrack> track);

	void Initialize() override;
	void Update(uint64_t delta) override;
	void Draw(uint64_t delta) override;			// 中身は空（実描画はDrawLate()）
	void DrawLate(uint64_t delta) override;
	void Finalize() override;

private:
	// 筋の長さ。GlobalTuning の長さと、1フレームに進む距離（の少し長め）の、長いほう
	float EffectiveLength(const struct GlobalTuningValues& tune, float deltaSeconds) const;

	// 光の筋（長い板）を1枚描く。axis方向に length の長さ、カメラの方を向いた向きに width の太さ。筋用の画像（s_LineSprite）を使う
	static void DrawStreak(const Vector3& center, const Vector3& axis, float length, float width, const Vector3& cameraPos, float r, float g, float b, float alpha);

	Vector3 m_origin{ 0.0f, 0.0f, 0.0f };		// 始点（発射時に固定）
	const FPSCamera* m_TrackedCamera = nullptr;	// ADS時のみ非nullptr（Player側が所有するカメラを指すだけで、寿命管理はしない）
	float m_speed = 250.0f;						// 実弾が消えた後に、尾が先端へ追いつく速さ（m/秒）

	// 実弾と共有する、弾の位置の情報
	std::shared_ptr<BulletTrack> m_Track;

	// 筋の尾（始点からの距離）。実弾が飛んでいる間は、「先端の距離 − 筋の長さ」に追従する。実弾が消えたら、先端へ追いつくまで進む
	float m_Tail = 0.0f;

	// 発射からの経過時間。実弾が消えて、尾が先端に追いついたら、自分でDestroy()する（上限は、念のため）
	float m_timer = 0.0f;

	// 光の画像（全インスタンスで共有。最初の1回だけ生成し、プログラム終了まで保持する）
	// ※ 画像は、中心に、平らな明るい部分があり、縁だけが、なめらかに消える形。細い板（遠くの筋は、画面で2ピクセルほど）でも、
	//   画素の中心が、明るい部分に当たり、暗く・消えて見えないようにするため（山型の画像だと、細い板は、山の裾しか写らず、暗くなる）
	static std::unique_ptr<CSprite> s_GlowSprite;	// 丸いぼかし（先端の光の玉用）
	static std::unique_ptr<CSprite> s_LineSprite;	// 棒状（筋用。長さの向きは、ほぼ一定で、両端だけ短く消える）
};
