#pragma once

#include "imgui/imgui.h"
#include "commontypes.h"

/**
 * @file MenuUI.h
 * @brief タイトル画面・ポーズ・結果の画面などで使う、メニュー画面の部品
 * @details
 *   ・文字は、ImGui の描画リスト（ImDrawList）に、直接描く。ImGui のウィンドウは使わない
 *     （ウィンドウの枠・余白・フォーカスの影響を受けず、位置と大きさを、画面の比率で決められるため）
 *   ・大きな文字（NotoSansJP。SIL OFL）は、使う文字だけをフォントに登録する（全文字を登録すると、起動が重くなるため）。
 *     表示する文字列は、すべて MenuUI.cpp にまとめてある。文字列を足したら、そこに足せば、フォントにも登録される
 *   ・背景の3D（砂漠の広場）を映すカメラの動きも、ここに置く（タイトル画面が使う）
 */
namespace MenuUI
{
	// ---- フォントの種類 ----
	enum class FontKind
	{
		Logo,		// ロゴ・大きな数字（NotoSansJP Black）
		Heading,	// 見出し（NotoSansJP Bold）
		Body,		// 本文（NotoSansJP Medium）
	};

	// ---- 表示する文字列（定義は MenuUI.cpp）----
	extern const char* const TEXT_LOGO;
	extern const char* const TEXT_TITLE_PROMPT;

	// ポーズ・終了の確認・結果の画面
	extern const char* const TEXT_PAUSE_HEADING;
	extern const char* const TEXT_PAUSE_RESUME;
	extern const char* const TEXT_PAUSE_TO_TITLE;
	extern const char* const TEXT_PAUSE_QUIT;
	extern const char* const TEXT_PAUSE_HINT;
	extern const char* const TEXT_QUIT_CONFIRM;
	extern const char* const TEXT_QUIT_NO;
	extern const char* const TEXT_QUIT_YES;
	extern const char* const TEXT_QUIT_HINT;
	extern const char* const TEXT_RESULT_HEADING;
	extern const char* const TEXT_RESULT_ACCURACY;
	extern const char* const TEXT_RESULT_HEADSHOT;

	// 射撃訓練場のチャレンジ
	extern const char* const TEXT_CHALLENGE_SCOUT;
	extern const char* const TEXT_CHALLENGE_START_PROMPT;
	extern const char* const TEXT_CHALLENGE_FIRST_SHOT;
	extern const char* const TEXT_CHALLENGE_TIME;
	extern const char* const TEXT_CHALLENGE_HITS;
	extern const char* const TEXT_CHALLENGE_BEST;
	extern const char* const TEXT_CHALLENGE_NEW_BEST;
	extern const char* const TEXT_CHALLENGE_CLOSE;
	extern const char* const TEXT_CHALLENGE_QUIT_PROMPT;

	// ロード画面
	extern const char* const TEXT_LOADING;

	// タイトルの背景の広場の、半分の長さ（正方形）
	constexpr float BACKDROP_STAGE_HALF_SIZE = 20.0f;
	// 背景の広場の、壁の高さ。ゲーム中のステージの壁（ArenaStage::WALL_HEIGHT）は、囲われ感を減らすため高くしたが、背景は、空が見える、これまでの高さのまま
	constexpr float BACKDROP_WALL_HEIGHT = 6.0f;

	// ---- フォント ----
	// メニュー用のフォントを、ImGui のフォントの一覧に足す。DebugUI::Init の中で、io.Fonts->Build() の前に呼ぶ
	// ※ フォントのファイルが無い時は、足さない（GetFont は、ImGui の標準のフォントを返す。表示は崩れるが、動作は続く）
	void AddFonts(ImGuiIO& io);

	// 種類に対応するフォントを返す
	ImFont* GetFont(FontKind kind);

	// ---- 配色（alpha は 0〜1）----
	ImU32 Accent(float alpha = 1.0f);	// 強調色（オレンジ。資料と同じ色）
	ImU32 White(float alpha = 1.0f);
	ImU32 Gray(float alpha = 1.0f);

	// 画面の高さ / 864。座標や文字の大きさに掛けて、画面の大きさが変わっても、同じ見た目にする
	float GetScale();

	// ---- 文字の描画 ----
	// 文字の大きさ（ピクセル）
	ImVec2 CalcTextSize(FontKind kind, float size, const char* text);

	// 影付きの文字。pos は、文字の左上
	void DrawTextShadow(ImDrawList* drawList, FontKind kind, float size, ImVec2 pos, ImU32 color, const char* text, float shadowOffset);

	// 影付きの文字。center を、文字の中心にして描く
	void DrawTextCentered(ImDrawList* drawList, FontKind kind, float size, ImVec2 center, ImU32 color, const char* text, float shadowOffset);

	// 字間を広げた文字（ロゴ用。半角の文字だけ）。center を、文字の中心にして描く。tracking は、1文字ごとに足す幅（ピクセル）
	void DrawTextSpacedCentered(ImDrawList* drawList, FontKind kind, float size, ImVec2 center, ImU32 color, const char* text, float tracking, float shadowOffset);

	// ---- 画面全体の飾り ----
	// 画面全体を暗くし（dimAlpha）、上と下の縁を、さらに暗くする（edgeAlpha）。文字を読みやすくする
	void DrawVignette(ImDrawList* drawList, float dimAlpha, float edgeAlpha);

	// ---- ロード画面 ----
	// 黒い背景に、中央のタイトルロゴと、右下の「Loading」の文字・進行バーを描く。progress は 0〜1（バーの長さ）。
	// 画面全体を覆うので、描く先は、最前面の描画リスト（ImGui::GetForegroundDrawList）にする
	void DrawLoadingScreen(ImDrawList* drawList, float progress);

	// ---- 背景のカメラ ----
	// カメラの動きを進める（deltaSeconds：前のフレームからの秒数）。進み具合は、タイトルを出し直しても続く
	void UpdateBackdrop(float deltaSeconds);

	// 背景を映すカメラの、位置と、注視点を返す
	void GetBackdropCameraPose(Vector3& outPosition, Vector3& outLookat);
}
