#pragma once

#include	<cstdint>
#include	<memory>
#include	<vector>

#include	"GameObject.h"

class CSprite;

/**
 * @class TitleSmoke
 * @brief 画面全体に、薄い硝煙が、ゆっくり横へ流れ続ける演出（12/14。タイトル画面だけ）
 * @details
 *   タイトルは、ロゴが出たあと、画面が止まって見えるので、動き続けるものを足す（コンテストの規定：静止画面で止まらない）。
 *   ・煙の塊を、カメラの前の、画面に対する位置で持つ（カメラがどこを向いていても、画面全体に出る）
 *   ・左から右へ流れて、右の端から出たら、左の端から、また入る（いつまでも止まらない）
 *   ・手前と奥で、速さ・大きさが違う。少しずつ回り、上下にゆれる
 *   ・Start() を呼ぶまでは、描かない。呼んでから、FADE_SECONDS かけて、濃くなる
 *   ・数・大きさ・速さ・濃さは、TitleSmoke.cpp の先頭の定数（見て直す）
 *   画像は、マズルフラッシュの白い画像（muzzle_flash_3.png。煙の塊の形）を使う。
 *   描画は DrawLate()（ステージの後。奥行きは書き込まない）。ロゴは ImGui で上に描くので、煙はロゴの後ろになる。
 */
class TitleSmoke : public GameObject
{
public:
	TitleSmoke() = default;
	~TitleSmoke() override = default;

	// 画像を、先に作っておく（シーンの読み込み中に呼ぶ。2回目以降は、何もしない）
	static void Preload();

	// 煙を出し始める（何回呼んでもよい。2回目以降は、何もしない）
	void Start() { m_Started = true; }

	void Initialize() override;
	void Update(uint64_t delta) override;
	void Draw(uint64_t delta) override;			// 中身は空（実描画はDrawLate()）
	void DrawLate(uint64_t delta) override;
	void Finalize() override;

private:
	// 煙の塊1つぶんの、決まった性質（最初に作って、変えない）
	struct Puff
	{
		float depth;		// カメラから、前へ何 m の所に置くか
		float size;			// 大きさ（画面の高さに対する割合）
		float startX;		// 最初の横の位置（0〜1。流れる幅に対する割合）
		float height;		// 縦の位置（0＝画面の下の端、1＝上の端）
		float speed;		// 流れる速さ（画面の幅 ／ 秒）
		float roll;			// 最初の回転（ラジアン）
		float rollSpeed;	// 回る速さ（ラジアン／秒）
		float alpha;		// 濃さ
		float swayPhase;	// 上下のゆれの、ずれ
	};

	std::vector<Puff> m_Puffs;	// 奥のものから順に並べる（半透明は、奥から描く）
	bool m_Started = false;
	float m_Time = 0.0f;		// Start() してからの時間（秒）

	static std::unique_ptr<CSprite> s_Sprite;	// 全部の塊で共有する画像
};
