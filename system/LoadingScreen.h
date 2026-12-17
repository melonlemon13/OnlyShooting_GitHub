#pragma once

/**
 * @class LoadingScreen
 * @brief 起動時のロード画面（黒い背景に、中央にタイトルロゴ、右下に「Loading」の文字と、進行バー）
 * @details
 *   起動時の読み込みは、1本の同期処理（スレッドは分けていない）。そのため、読み込みの区切りごとに、
 *   Advance() で、バーを進めて、画面を1枚描く（描いている間は、読み込みは止まる）。
 *   ・バーは、読み込みにかかった時間に比例して進む。下の WEIGHT_* が、各段階の重み（かかった時間。ミリ秒）
 *   ・Begin() で出し始め、End() で終わる。出していない時（シーンを、あとから作る時など）は、Advance() は何もしない
 *   ・ロード画面を出している間は、ウィンドウのメッセージも処理する（「応答なし」にならないように）
 *
 *   ※ 重みは、12/7 に、Submission 構成で測った値（起動から、訓練場を作り終えるまで、約6.1秒）。
 *     読み込む物を増やした・減らした時は、測り直して、合計（WEIGHT_TOTAL）を合わせる。ずれても、バーは 100% を超えない
 */
class LoadingScreen
{
public:
	// ---- 各段階の重み（かかった時間。ミリ秒）----
	static constexpr float WEIGHT_SOUND = 120.0f;			// 音の初期化
	static constexpr float WEIGHT_BOT_MODEL = 2130.0f;		// Bot のモデルと動き
	static constexpr float WEIGHT_SCENE_BUILD = 270.0f;		// シーンの組み立て（床・壁・施設）。タイトルと訓練場で、1回ずつ
	static constexpr float WEIGHT_TARGET_MODEL = 150.0f;	// 的のモデル
	static constexpr float WEIGHT_WEAPON_MODEL = 1375.0f;	// 銃1丁ぶんのモデルと動き。訓練場は、ピストルと AR の2丁
	static constexpr float WEIGHT_PLAYER_REST = 430.0f;		// プレイヤーの残り（マズルフラッシュ・着弾の画像・図形の準備）

	// 全部の重みの合計（シーンの組み立て 2回、銃 2丁）
	static constexpr float WEIGHT_TOTAL =
		WEIGHT_SOUND + WEIGHT_BOT_MODEL + WEIGHT_SCENE_BUILD * 2.0f + WEIGHT_TARGET_MODEL + WEIGHT_WEAPON_MODEL * 2.0f + WEIGHT_PLAYER_REST;

	// ロード画面を出し始める（バーは 0）。最初の1枚を描く
	static void Begin();

	// 1つの段階が終わった。重み（ミリ秒）の分だけバーを進めて、画面を1枚描く。出していない時は、何もしない
	static void Advance(float weight);

	// バーを 100% にして、1枚描き、ロード画面を終える
	static void End();

	// 今、出しているか
	static bool IsActive() { return s_Active; }

private:
	// ウィンドウのメッセージを処理して、今の進みで、画面を1枚描く
	static void DrawFrame();

	static bool s_Active;
	static float s_Done;	// ここまでに終わった段階の、重みの合計
};
