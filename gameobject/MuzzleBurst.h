#pragma once

#include	<cstdint>
#include	<memory>

#include	"GameObject.h"

class CSprite;

/**
 * @class MuzzleBurst
 * @brief 弾が出る点に、発砲の閃光と煙を出すだけのGameObject（12/11。タイトル画面の演出用）
 * @details
 *   ゲーム本編では使わない。タイトルでは、銃を出さないので、弾が、何も無い空中から、いきなり現れて見えてしまう。
 *   そこで、弾が出る点に、発砲の閃光と、銃口の煙を出して、「ここで撃った」と分かるようにする（ユーザー：虚無から弾が出ているところは見せたくない）。
 *   ・閃光：本編のマズルフラッシュと同じ画像（muzzle_flash_1〜3.png。オレンジ → 中間 → 白）を、時間で切り替える。カメラの方を向く板。小さくなりながら消える
 *   ・煙：マズルフラッシュの白い画像（muzzle_flash_3.png。煙の塊の形）。数個の塊が、少し前へ流れながら、広がって、薄くなって消える
 *   ・時間は、GameObject に渡される delta（スローモーションの倍率が掛かる）で進む。遅い間は、閃光も煙も、ゆっくり見える
 *   ・形・大きさ・時間・明るさの値は、MuzzleBurst.cpp の先頭の定数（見て直す）
 *   描画は DrawLate()（ステージの後。壁との前後判定が効く。奥行きは書き込まない）。
 */
class MuzzleBurst : public GameObject
{
public:
	MuzzleBurst() = default;
	~MuzzleBurst() override = default;

	// 画像を、先に作っておく。最初の1発の瞬間に、読み込みで、画面が止まらないようにするため
	// （シーンの読み込み中に、1回呼ぶ。2回目以降は、何もしない）
	static void Preload();

	// 撃った瞬間に1回呼ぶ設定処理
	//   origin    … 弾が出る点（閃光と煙の中心）
	//   direction … 弾の向き（正規化済み）。煙が、この向きへ流れる
	void Setup(const Vector3& origin, const Vector3& direction);

	void Initialize() override;
	void Update(uint64_t delta) override;
	void Draw(uint64_t delta) override;			// 中身は空（実描画はDrawLate()）
	void DrawLate(uint64_t delta) override;
	void Finalize() override;

private:
	Vector3 m_Origin{ 0.0f, 0.0f, 0.0f };
	Vector3 m_Direction{ 0.0f, 0.0f, 1.0f };
	float m_Age = 0.0f;		// 撃ってからの時間（秒。スローモーションの倍率が掛かる）

	// 画像（全インスタンスで共有。最初の1回だけ生成し、プログラム終了まで保持する）
	static constexpr int FLASH_STAGE_COUNT = 3;
	static std::unique_ptr<CSprite> s_FlashSprites[FLASH_STAGE_COUNT];
	static std::unique_ptr<CSprite> s_SmokeSprite;
};
