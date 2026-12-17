#include "MenuUI.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <filesystem>

namespace MenuUI
{
	// ---- 表示する文字列 ----
	// ※ ここに書いた文字は、すべてフォントに登録される（AddFonts）。文字列を足したら、下の MENU_STRINGS にも足すこと
	const char* const TEXT_LOGO = "ONLY SHOOTING";
	const char* const TEXT_TITLE_PROMPT = "クリックでスタート";
	// ポーズ・終了の確認・結果の画面
	const char* const TEXT_PAUSE_HEADING = "ポーズ";
	const char* const TEXT_PAUSE_RESUME = "再開";
	const char* const TEXT_PAUSE_TO_TITLE = "タイトルへ";
	const char* const TEXT_PAUSE_QUIT = "ゲームを終了";
	const char* const TEXT_PAUSE_HINT = "ESC：再開";
	const char* const TEXT_QUIT_CONFIRM = "ゲームを終了しますか？";
	const char* const TEXT_QUIT_NO = "いいえ";
	const char* const TEXT_QUIT_YES = "はい";
	const char* const TEXT_QUIT_HINT = "ESC：閉じる";
	const char* const TEXT_RESULT_HEADING = "結果";
	const char* const TEXT_RESULT_ACCURACY = "命中率";
	const char* const TEXT_RESULT_HEADSHOT = "ヘッドショット率";
	// 射撃訓練場のチャレンジ
	const char* const TEXT_CHALLENGE_SCOUT = "フリックチャレンジ";
	const char* const TEXT_CHALLENGE_START_PROMPT = "E：チャレンジを始める";
	const char* const TEXT_CHALLENGE_FIRST_SHOT = "最初の1発で開始";
	const char* const TEXT_CHALLENGE_TIME = "残り時間";
	const char* const TEXT_CHALLENGE_HITS = "当てた数";
	const char* const TEXT_CHALLENGE_BEST = "自己ベスト";
	const char* const TEXT_CHALLENGE_NEW_BEST = "自己ベスト更新！";
	const char* const TEXT_CHALLENGE_CLOSE = "E：閉じる";
	const char* const TEXT_CHALLENGE_QUIT_PROMPT = "E：チャレンジをやめる";
	// ロード画面
	const char* const TEXT_LOADING = "Loading";

	namespace
	{
		// フォントに登録する文字列の一覧（上の文字列と、同じもの）
		const char* const MENU_STRINGS[] =
		{
			TEXT_LOGO, TEXT_TITLE_PROMPT,
			TEXT_PAUSE_HEADING, TEXT_PAUSE_RESUME, TEXT_PAUSE_TO_TITLE, TEXT_PAUSE_QUIT, TEXT_PAUSE_HINT,
			TEXT_QUIT_CONFIRM, TEXT_QUIT_NO, TEXT_QUIT_YES, TEXT_QUIT_HINT,
			TEXT_RESULT_HEADING, TEXT_RESULT_ACCURACY, TEXT_RESULT_HEADSHOT,
			TEXT_CHALLENGE_SCOUT, TEXT_CHALLENGE_START_PROMPT, TEXT_CHALLENGE_FIRST_SHOT, TEXT_CHALLENGE_TIME,
			TEXT_CHALLENGE_HITS, TEXT_CHALLENGE_BEST, TEXT_CHALLENGE_NEW_BEST, TEXT_CHALLENGE_CLOSE, TEXT_CHALLENGE_QUIT_PROMPT,
			TEXT_LOADING,
		};

		// フォントのファイルと、読み込む大きさ（ピクセル）。描く時は、この大きさを基準に、拡大・縮小する
		constexpr const char* FONT_PATH_LOGO = "assets/font/NotoSansJP-Black.otf";
		constexpr const char* FONT_PATH_HEADING = "assets/font/NotoSansJP-Bold.otf";
		constexpr const char* FONT_PATH_BODY = "assets/font/NotoSansJP-Medium.otf";
		constexpr float FONT_PIXEL_LOGO = 96.0f;
		constexpr float FONT_PIXEL_HEADING = 44.0f;
		constexpr float FONT_PIXEL_BODY = 26.0f;

		ImFont* s_fonts[3] = { nullptr, nullptr, nullptr };

		// 画面の高さの基準（この高さのとき、倍率は 1.0）
		constexpr float BASE_SCREEN_HEIGHT = 864.0f;

		// 背景のカメラ：広場の中を、円を描いて、ゆっくり進む
		constexpr float BACKDROP_RADIUS = 9.0f;			// 円の半径（m）
		constexpr float BACKDROP_HEIGHT = 2.2f;			// カメラの高さ（m）
		constexpr float BACKDROP_ANGULAR_SPEED = 0.05f;	// 1秒あたりの回る角度（ラジアン）。約125秒で1周
		constexpr float BACKDROP_LOOK_DISTANCE = 12.0f;	// 注視点までの距離（m）
		constexpr float BACKDROP_LOOK_DROP = 0.6f;		// 注視点を、カメラより低くする量（m）。やや見下ろす
		constexpr float TWO_PI = 6.28318530718f;

		float s_backdropAngle = 0.0f;

		// 色の各成分（0〜255）を、alpha（0〜1）を掛けて、ImU32 にする
		ImU32 MakeColor(int r, int g, int b, float alpha)
		{
			const float clamped = (std::max)(0.0f, (std::min)(1.0f, alpha));
			return IM_COL32(r, g, b, static_cast<int>(clamped * 255.0f));
		}

		// フォントを足す。ファイルが無い時は、nullptr を返す
		ImFont* AddOneFont(ImGuiIO& io, const char* path, float pixelSize, const ImWchar* ranges)
		{
			if (!std::filesystem::exists(path))
			{
				return nullptr;
			}

			ImFontConfig config;
			config.OversampleH = 2;
			config.OversampleV = 1;
			return io.Fonts->AddFontFromFileTTF(path, pixelSize, &config, ranges);
		}
	}

	void AddFonts(ImGuiIO& io)
	{
		// 使う文字だけを登録する（半角の英数字は、全部）
		// ※ ranges は、io.Fonts->Build() が終わるまで、残しておく必要がある
		static ImVector<ImWchar> s_ranges;
		ImFontGlyphRangesBuilder builder;
		builder.AddRanges(io.Fonts->GetGlyphRangesDefault());
		for (const char* text : MENU_STRINGS)
		{
			builder.AddText(text);
		}
		builder.BuildRanges(&s_ranges);

		s_fonts[static_cast<int>(FontKind::Logo)] = AddOneFont(io, FONT_PATH_LOGO, FONT_PIXEL_LOGO, s_ranges.Data);
		s_fonts[static_cast<int>(FontKind::Heading)] = AddOneFont(io, FONT_PATH_HEADING, FONT_PIXEL_HEADING, s_ranges.Data);
		s_fonts[static_cast<int>(FontKind::Body)] = AddOneFont(io, FONT_PATH_BODY, FONT_PIXEL_BODY, s_ranges.Data);
	}

	ImFont* GetFont(FontKind kind)
	{
		ImFont* font = s_fonts[static_cast<int>(kind)];
		return (font != nullptr) ? font : ImGui::GetFont();
	}

	ImU32 Accent(float alpha) { return MakeColor(232, 89, 12, alpha); }
	ImU32 White(float alpha) { return MakeColor(244, 244, 244, alpha); }
	ImU32 Gray(float alpha) { return MakeColor(176, 182, 190, alpha); }

	float GetScale()
	{
		return ImGui::GetIO().DisplaySize.y / BASE_SCREEN_HEIGHT;
	}

	ImVec2 CalcTextSize(FontKind kind, float size, const char* text)
	{
		return GetFont(kind)->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
	}

	void DrawTextShadow(ImDrawList* drawList, FontKind kind, float size, ImVec2 pos, ImU32 color, const char* text, float shadowOffset)
	{
		ImFont* font = GetFont(kind);

		// 影：文字と同じ形を、右下へずらして、暗い色で先に描く
		if (shadowOffset > 0.0f)
		{
			const float colorAlpha = static_cast<float>((color >> IM_COL32_A_SHIFT) & 0xFF) / 255.0f;
			drawList->AddText(font, size, ImVec2(pos.x + shadowOffset, pos.y + shadowOffset * 1.2f), MakeColor(0, 0, 0, 0.6f * colorAlpha), text);
		}
		drawList->AddText(font, size, pos, color, text);
	}

	void DrawTextCentered(ImDrawList* drawList, FontKind kind, float size, ImVec2 center, ImU32 color, const char* text, float shadowOffset)
	{
		const ImVec2 textSize = CalcTextSize(kind, size, text);
		DrawTextShadow(drawList, kind, size, ImVec2(center.x - textSize.x * 0.5f, center.y - textSize.y * 0.5f), color, text, shadowOffset);
	}

	void DrawTextSpacedCentered(ImDrawList* drawList, FontKind kind, float size, ImVec2 center, ImU32 color, const char* text, float tracking, float shadowOffset)
	{
		// 全体の幅を測る（最後の文字の後ろには、字間を足さない）
		float totalWidth = 0.0f;
		float height = 0.0f;
		int count = 0;
		for (const char* p = text; *p != '\0'; ++p)
		{
			const char one[2] = { *p, '\0' };
			const ImVec2 charSize = CalcTextSize(kind, size, one);
			totalWidth += charSize.x;
			height = (std::max)(height, charSize.y);
			++count;
		}
		if (count > 1)
		{
			totalWidth += tracking * static_cast<float>(count - 1);
		}

		// 左から、1文字ずつ描く
		float x = center.x - totalWidth * 0.5f;
		const float y = center.y - height * 0.5f;
		for (const char* p = text; *p != '\0'; ++p)
		{
			const char one[2] = { *p, '\0' };
			DrawTextShadow(drawList, kind, size, ImVec2(x, y), color, one, shadowOffset);
			x += CalcTextSize(kind, size, one).x + tracking;
		}
	}

	void DrawVignette(ImDrawList* drawList, float dimAlpha, float edgeAlpha)
	{
		const ImVec2 screen = ImGui::GetIO().DisplaySize;

		// 全体を暗くする
		if (dimAlpha > 0.0f)
		{
			drawList->AddRectFilled(ImVec2(0.0f, 0.0f), screen, MakeColor(0, 0, 0, dimAlpha));
		}

		// 上と下の縁を、さらに暗くする（画面の上の35%と、下の35%）
		const ImU32 edge = MakeColor(0, 0, 0, edgeAlpha);
		const ImU32 clear = MakeColor(0, 0, 0, 0.0f);
		drawList->AddRectFilledMultiColor(ImVec2(0.0f, 0.0f), ImVec2(screen.x, screen.y * 0.35f), edge, edge, clear, clear);
		drawList->AddRectFilledMultiColor(ImVec2(0.0f, screen.y * 0.65f), screen, clear, clear, edge, edge);
	}

	void DrawLoadingScreen(ImDrawList* drawList, float progress)
	{
		const ImVec2 screen = ImGui::GetIO().DisplaySize;
		const float s = GetScale();
		progress = (std::max)(0.0f, (std::min)(1.0f, progress));

		// 黒い背景（画面全体）
		drawList->AddRectFilled(ImVec2(0.0f, 0.0f), screen, MakeColor(0, 0, 0, 1.0f));

		// ---- タイトルロゴ（画面の中央）----
		// ※ 位置・大きさ・字間・下の線は、タイトル画面（TitleScene）の、出そろった後と同じ。
		//   ロード画面から、タイトルへ移っても、ロゴが同じ場所に見える
		constexpr float LOGO_CENTER_Y_RATIO = 0.40f;
		constexpr float LOGO_SIZE = 104.0f;
		constexpr float LOGO_TRACKING = 14.0f;
		constexpr float LOGO_LINE_HALF_WIDTH = 300.0f;
		const float logoSize = LOGO_SIZE * s;
		const ImVec2 logoCenter(screen.x * 0.5f, screen.y * LOGO_CENTER_Y_RATIO);
		DrawTextSpacedCentered(drawList, FontKind::Logo, logoSize, logoCenter, White(), TEXT_LOGO, LOGO_TRACKING * s, 4.0f * s);
		const float lineY = logoCenter.y + logoSize * 0.72f;
		drawList->AddRectFilled(ImVec2(screen.x * 0.5f - LOGO_LINE_HALF_WIDTH * s, lineY),
			ImVec2(screen.x * 0.5f + LOGO_LINE_HALF_WIDTH * s, lineY + 4.0f * s), Accent());

		// ---- 右下：「Loading」の文字と、進行バー ----
		// バーの下の端が、画面の下から MARGIN_BOTTOM、右の端が、画面の右から MARGIN_RIGHT。文字は、バーの右端にそろえる
		constexpr float MARGIN_RIGHT = 64.0f;
		constexpr float MARGIN_BOTTOM = 56.0f;
		constexpr float BAR_WIDTH = 360.0f;
		constexpr float BAR_HEIGHT = 6.0f;
		constexpr float TEXT_SIZE = 30.0f;
		constexpr float TEXT_GAP = 12.0f;	// 文字とバーの間

		const float barRight = screen.x - MARGIN_RIGHT * s;
		const float barLeft = barRight - BAR_WIDTH * s;
		const float barBottom = screen.y - MARGIN_BOTTOM * s;
		const float barTop = barBottom - BAR_HEIGHT * s;

		const ImVec2 textSize = CalcTextSize(FontKind::Heading, TEXT_SIZE * s, TEXT_LOADING);
		DrawTextShadow(drawList, FontKind::Heading, TEXT_SIZE * s,
			ImVec2(barRight - textSize.x, barTop - TEXT_GAP * s - textSize.y), White(), TEXT_LOADING, 2.0f * s);

		// 灰色の溝に、強調色（オレンジ）が、左から伸びる
		drawList->AddRectFilled(ImVec2(barLeft, barTop), ImVec2(barRight, barBottom), Gray(0.35f));
		if (progress > 0.0f)
		{
			drawList->AddRectFilled(ImVec2(barLeft, barTop), ImVec2(barLeft + BAR_WIDTH * s * progress, barBottom), Accent());
		}
	}

	void UpdateBackdrop(float deltaSeconds)
	{
		// シーンの初期化が長い時の、最初のフレームで、カメラが飛ばないように、1フレームの時間に上限を決める
		deltaSeconds = (std::min)(deltaSeconds, 0.05f);

		s_backdropAngle += deltaSeconds * BACKDROP_ANGULAR_SPEED;
		if (s_backdropAngle > TWO_PI)
		{
			s_backdropAngle -= TWO_PI;
		}
	}

	void GetBackdropCameraPose(Vector3& outPosition, Vector3& outLookat)
	{
		const float a = s_backdropAngle;

		// 円の上を進む。高さは、ごくわずかに、ゆれる
		outPosition = Vector3(
			BACKDROP_RADIUS * std::cos(a),
			BACKDROP_HEIGHT + 0.15f * std::sin(a * 3.0f),
			BACKDROP_RADIUS * std::sin(a));

		// 向きは、進行方向（円の接線）。少し見下ろす
		const Vector3 tangent(-std::sin(a), 0.0f, std::cos(a));
		outLookat = outPosition + tangent * BACKDROP_LOOK_DISTANCE + Vector3(0.0f, -BACKDROP_LOOK_DROP, 0.0f);
	}
}
