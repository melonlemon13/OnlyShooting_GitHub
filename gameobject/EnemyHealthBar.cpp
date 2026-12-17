#include "EnemyHealthBar.h"
#include "EnemyBot.h"
#include "../system/FPSCamera.h"
#include "../system/StageCollider.h"
#include "EnemyBotTuning.h"	// 体力バー・ダメージ数字の値（11/30 に、全体設定から移した）
#include "../system/imgui/imgui.h"
#include "../system/MenuUI.h"	// 影つきの文字（ダメージ数字）
#include <cstdio>
#include <vector>
#include <algorithm>

namespace
{
	// 十字線の真正面を調べる距離（m）。ステージの大きさ（最大でも、100m ほど）より、十分に長い
	constexpr float CHECK_DISTANCE = 150.0f;

	// 大きさの値の基準にしている、画面の高さ（ピクセル）
	constexpr float REFERENCE_SCREEN_HEIGHT = 1080.0f;

	// 色（体力がある部分＝白、ない部分＝赤、枠＝黒）。11/24：体力がある部分を、緑から白に変えた（あなたの指示）
	const ImU32 COLOR_FRAME = IM_COL32(0, 0, 0, 235);
	const ImU32 COLOR_HEALTH = IM_COL32(255, 255, 255, 255);
	const ImU32 COLOR_LOST = IM_COL32(215, 45, 45, 255);

	// ダメージ数字の色（透明度は、消える時に下げる）。累計の数字の全体を、一番新しい命中に合わせて塗る（12/5）
	const ImVec4 DAMAGE_NUMBER_COLOR(255.0f, 255.0f, 255.0f, 255.0f);			// 通常：白
	const ImVec4 DAMAGE_NUMBER_HEADSHOT_COLOR(255.0f, 215.0f, 0.0f, 255.0f);	// ヘッドショット：黄色

	// ダメージ数字と、バー（枠の上の辺）との間のすき間（ピクセル。基準の距離での値。バーと同じ割合で変わる）
	constexpr float DAMAGE_NUMBER_GAP = 3.0f;
	// ダメージ数字の影の、ずらす量（ピクセル。基準の距離での値）
	constexpr float DAMAGE_NUMBER_SHADOW = 1.5f;

	// ダメージ数字が消える時の、上へのフェードアウト（11/29。あなたの指定：0.5秒で、文字1つ分、上へ）
	constexpr float DAMAGE_NUMBER_FADE_SECONDS = 0.5f;
	constexpr float DAMAGE_NUMBER_FADE_RISE = 1.0f;	// 上へ動く距離（文字の高さの何倍か）

	// ---- ダメージ数字の表示（11/29）----
	// ※ Bot が倒されて消えても、数字は残す（あなたの指示）。そのため、数字は Bot とは別に、ここで持つ。
	//   表示する位置は、世界の中の点（Bot の頭の上）と、そこからの画面上のずれ（ピクセル）で持つ。
	//   カメラが動いても、数字は、その世界の点に付いて見える
	enum class DamageNumberPhase
	{
		Showing,	// 視点が Bot に合っていて、累計が 0 より大きい間。バーの左上に、今の累計を出す
		Holding,	// Bot が倒された後。その場に、そのまま残す（「戻す時間」の間）
		Fading,		// 上へ動きながら、薄くなって消える（視点が外れた・累計が戻った・残す時間が終わった）
	};

	struct DamageNumber
	{
		const EnemyBot* bot = nullptr;	// Showing の間だけ、その Bot（比べるだけで、中身には触らない）。それ以外は nullptr
		const TargetBoard* target = nullptr;	// 的の数字の時だけ、その的（比べるだけで、中身には触らない。的の数字は、Holding のまま使う）
		bool centered = false;			// true：的の数字（的の上の中央に出す）。false：Bot の数字（バーの左上）
		DamageNumberPhase phase = DamageNumberPhase::Showing;
		float timer = 0.0f;				// Holding・Fading になってからの時間（秒）
		int value = 0;					// 出す数字
		bool headshot = false;			// 一番新しい命中がヘッドショットか（true なら黄色。消える動きの間も、この色のまま）
		Vector3 anchor{};				// 世界の中の基準の点（Bot の頭の上。体力バーの下の辺の中心）
		ImVec2 offset{};				// 基準の点の画面位置から、文字の左上までのずれ（ピクセル）
		float fontSize = 0.0f;			// 文字の大きさ（ピクセル）
		bool needsLayout = false;		// true：offset・fontSize を、まだ決めていない（倒された時に、初めて作った数字）。次の描画で決める
	};

	std::vector<DamageNumber> s_damageNumbers;

	// 斜めの端を持つ、平行四辺形を描く
	//   left・right : 下の辺の、左端・右端の X。top・bottom : 上の辺・下の辺の Y
	//   slant       : 上の辺を、下の辺より、右へずらす量（左右の端が、斜めになる）
	void FillParallelogram(ImDrawList* drawList, float left, float right, float top, float bottom, float slant, ImU32 color)
	{
		if (right <= left)
		{
			return;
		}
		// ※ ImGui の AddConvexPolyFilled は、点の並びが、画面で時計回りであることを前提にする。逆回りだと、何も描かれない
		const ImVec2 points[4] =
		{
			ImVec2(left + slant, top),			// 左上
			ImVec2(right + slant, top),			// 右上
			ImVec2(right, bottom),				// 右下
			ImVec2(left, bottom),				// 左下
		};
		drawList->AddConvexPolyFilled(points, 4, color);
	}

	// 世界の中の点を、画面の位置（ピクセル）に直す。視点の後ろなら false。outDepth は、カメラの正面方向の奥行き（m）
	bool ProjectToScreen(const FPSCamera& camera, const Vector3& world, ImVec2& outScreen, float& outDepth)
	{
		const Matrix4x4 viewProj = camera.GetViewMatrix() * camera.GetProjMatrix();
		const Vector4 clip = Vector4::Transform(Vector4(world.x, world.y, world.z, 1.0f), viewProj);
		if (clip.w <= 0.0001f)
		{
			return false;		// 視点の後ろ
		}
		const ImGuiIO& io = ImGui::GetIO();
		const float ndcX = clip.x / clip.w;
		const float ndcY = clip.y / clip.w;
		outScreen = ImVec2((ndcX * 0.5f + 0.5f) * io.DisplaySize.x, (0.5f - ndcY * 0.5f) * io.DisplaySize.y);
		outDepth = clip.w;
		return true;
	}

	// バーの形（画面の位置・大きさ）
	struct BarLayout
	{
		float scale = 1.0f;		// 大きさの倍率（解像度と、距離による）
		float width = 0.0f, height = 0.0f, slant = 0.0f, frame = 0.0f;
		float left = 0.0f, right = 0.0f, top = 0.0f, bottom = 0.0f;
	};

	// 基準の点の画面位置（base）と、奥行き（depth）から、バーの形を決める
	BarLayout ComputeBarLayout(const EnemyBotTuningValues& tuning, const ImVec2& base, float depth)
	{
		// ※ 大きさは、画面の高さ 1080 を基準にした値。解像度が違うと、同じ割合で拡大・縮小する
		// ※ 距離に応じて、実際の遠近と同じ割合で変える（11/28）。depth は、カメラの正面方向の奥行き（m）なので、
		//   「基準の距離 ÷ 奥行き」を掛ける（基準の距離で 1 倍、2倍遠ければ 0.5 倍）
		//   ※ 奥行きが、ごく小さい時に、割り算が大きくなりすぎないよう、0.1m より近くは、0.1m として扱う（計算の安全のため）
		float distanceScale = tuning.healthBarReferenceDistance / (std::max)(depth, 0.1f);
		// ※ 基本的に同じ大きさで見せるため、幅が、下限〜上限（ピクセル）に収まるよう、倍率を止める（11/28）。
		//   高さ・斜め・枠の太さ・ダメージ数字も、同じ倍率を使うので、同じ割合で止まる
		if (tuning.healthBarWidth > 0.0f)
		{
			const float lower = tuning.healthBarMinWidth / tuning.healthBarWidth;
			const float upper = tuning.healthBarMaxWidth / tuning.healthBarWidth;
			distanceScale = std::clamp(distanceScale, (std::min)(lower, upper), (std::max)(lower, upper));
		}

		BarLayout layout;
		layout.scale = (ImGui::GetIO().DisplaySize.y / REFERENCE_SCREEN_HEIGHT) * distanceScale;
		layout.width = tuning.healthBarWidth * layout.scale;
		layout.height = tuning.healthBarHeight * layout.scale;
		layout.slant = tuning.healthBarSlant * layout.scale;
		layout.frame = tuning.healthBarFrame * layout.scale;
		// 斜めに傾いたぶん、全体の見た目の中心が、ずれないように、左右の位置をそろえる
		layout.left = base.x - (layout.width + layout.slant) * 0.5f;
		layout.right = layout.left + layout.width;
		layout.bottom = base.y;
		layout.top = layout.bottom - layout.height;
		return layout;
	}

	// ダメージ数字の、文字の大きさと、基準の点からのずれを決める（バーの左上：文字の左の端を、枠の左上の角にそろえ、下の端を、枠の上から少し離す）
	void LayoutDamageNumber(const EnemyBotTuningValues& tuning, const BarLayout& bar, const ImVec2& base, int value, float& outFontSize, ImVec2& outOffset)
	{
		char text[16];
		snprintf(text, sizeof(text), "%d", value);
		outFontSize = tuning.damageNumberSize * bar.scale;
		const ImVec2 textSize = MenuUI::CalcTextSize(MenuUI::FontKind::Heading, outFontSize, text);
		const float textLeft = (bar.left - bar.frame) + bar.slant;
		const float textTop = (bar.top - bar.frame) - DAMAGE_NUMBER_GAP * bar.scale - textSize.y;
		outOffset = ImVec2(textLeft - base.x, textTop - base.y);
	}

	// 的の数字の、文字の大きさと、基準の点（的の上の中央）からのずれを決める（文字の下の端の中央を、基準の点より少し上にそろえる）
	void LayoutCenteredNumber(const EnemyBotTuningValues& tuning, const BarLayout& bar, int value, float& outFontSize, ImVec2& outOffset)
	{
		char text[16];
		snprintf(text, sizeof(text), "%d", value);
		outFontSize = tuning.damageNumberSize * bar.scale;
		const ImVec2 textSize = MenuUI::CalcTextSize(MenuUI::FontKind::Heading, outFontSize, text);
		outOffset = ImVec2(-textSize.x * 0.5f, -DAMAGE_NUMBER_GAP * bar.scale - textSize.y);
	}

	// 視点の真正面（十字線の真ん中）にいて、間に壁が無い、生きている Bot を探す。いなければ nullptr
	// ※ 弾が当たる判定（頭・胴・腕・足）と同じ形で調べるので、「撃てば当たる所」に、視点が合った時だけ見つかる
	EnemyBot* FindAimedBot(const FPSCamera& camera)
	{
		const Vector3 from = camera.GetEyePosition();
		const Vector3 to = from + camera.GetForward() * CHECK_DISTANCE;

		EnemyBotHit hit;
		EnemyBot* enemy = nullptr;
		if (!EnemyBot::RaycastAll(from, to, hit, &enemy) || enemy == nullptr || !enemy->IsAlive())
		{
			return nullptr;
		}

		// 視点と Bot の間に、ステージ（壁・台など）があれば、見つからない扱い
		StageHit stageHit;
		if (StageCollider::Raycast(from, to, stageHit) && stageHit.t < hit.t)
		{
			return nullptr;
		}
		return enemy;
	}

	// 視点から、Bot の胴の中心までの間に、ステージ（壁・台など）があるか（壁越しなら true）
	bool IsHiddenByStage(const FPSCamera& camera, const EnemyBot* bot)
	{
		StageHit stageHit;
		return StageCollider::Raycast(camera.GetEyePosition(), bot->GetBodyCenterPosition(), stageHit);
	}

	// 1体の Bot の頭の上に、体力バーを描く。描けたら true（視点の後ろなら false）。outBar・outBase・outWorld に、形と位置を返す
	bool DrawHealthBar(const EnemyBotTuningValues& tuning, ImDrawList* drawList, const FPSCamera& camera, const EnemyBot* bot,
		BarLayout& outBar, ImVec2& outBase, Vector3& outWorld)
	{
		outWorld = bot->GetHealthBarPosition(tuning.healthBarAboveHead);
		float depth = 0.0f;
		if (!ProjectToScreen(camera, outWorld, outBase, depth))
		{
			return false;
		}
		outBar = ComputeBarLayout(tuning, outBase, depth);
		const BarLayout& bar = outBar;

		// 黒い枠（外側）。内側の平行四辺形を、frame だけ、外へ広げる
		FillParallelogram(drawList, bar.left - bar.frame, bar.right + bar.frame, bar.top - bar.frame, bar.bottom + bar.frame, bar.slant, COLOR_FRAME);

		// 全体を赤（体力がない部分）で塗り、その上に、体力がある部分を白で塗る
		// ※ 白の右端も、同じ角度で斜めにする（平行四辺形の一部として、切る）
		const float ratio = (std::min)((std::max)(bot->GetHealthRatio(), 0.0f), 1.0f);
		FillParallelogram(drawList, bar.left, bar.right, bar.top, bar.bottom, bar.slant, COLOR_LOST);
		FillParallelogram(drawList, bar.left, bar.left + bar.width * ratio, bar.top, bar.bottom, bar.slant, COLOR_HEALTH);
		return true;
	}

	// Showing のダメージ数字のうち、その Bot のものを探す（無ければ nullptr）
	DamageNumber* FindShowing(const EnemyBot* bot)
	{
		for (DamageNumber& number : s_damageNumbers)
		{
			if (number.phase == DamageNumberPhase::Showing && number.bot == bot)
			{
				return &number;
			}
		}
		return nullptr;
	}
}

void EnemyHealthBar::Draw(const FPSCamera& camera)
{
	const EnemyBotTuningValues& tuning = EnemyBotTuning::Get();
	const ImGuiIO& io = ImGui::GetIO();
	const float deltaSeconds = io.DeltaTime;
	ImDrawList* drawList = ImGui::GetForegroundDrawList();

	// ---- ① 視点の真正面にいる Bot を探す ----
	EnemyBot* aimed = FindAimedBot(camera);

	// ---- ② ダメージ数字の状態を進める ----
	// ・Showing：視点が外れた、または、累計が 0 に戻ったら、その場から上へ消え始める（Fading）
	// ・Holding（倒された Bot の数字）：「戻す時間」がたったら、上へ消え始める
	// ・Fading：0.5秒で消える
	for (DamageNumber& number : s_damageNumbers)
	{
		if (number.phase == DamageNumberPhase::Showing)
		{
			if (number.bot != aimed || aimed->GetDamageComboTotal() <= 0)
			{
				number.phase = DamageNumberPhase::Fading;
				number.timer = 0.0f;
				number.bot = nullptr;
			}
		}
		else if (number.phase == DamageNumberPhase::Holding)
		{
			number.timer += deltaSeconds;
			if (number.timer >= tuning.damageNumberResetSeconds)
			{
				number.phase = DamageNumberPhase::Fading;
				number.timer = 0.0f;
			}
		}
		else
		{
			number.timer += deltaSeconds;
		}
	}
	s_damageNumbers.erase(std::remove_if(s_damageNumbers.begin(), s_damageNumbers.end(),
		[](const DamageNumber& number) { return number.phase == DamageNumberPhase::Fading && number.timer >= DAMAGE_NUMBER_FADE_SECONDS; }),
		s_damageNumbers.end());

	// ---- ③ 体力バーを描く ----
	// ・ダメージを与えた Bot は、視点を外しても、累計が戻るまで（最後に当ててから「戻す時間」の間）バーを残す（11/29。あなたの指示）。
	//   時間が来たら、すぐ消す。壁越しになったら、残る時間中でも出さない。視点の先の Bot と、両方出す
	// ※ 視点の先の Bot は、最後に描く（ほかのバーと重なった時に、手前に見えるように）
	for (const EnemyBot* bot : EnemyBot::GetEnemies())
	{
		if (bot == aimed || !bot->IsAlive() || bot->GetDamageComboTotal() <= 0)
		{
			continue;
		}
		if (IsHiddenByStage(camera, bot))
		{
			continue;
		}
		BarLayout bar;
		ImVec2 base;
		Vector3 world;
		DrawHealthBar(tuning, drawList, camera, bot, bar, base, world);
	}

	if (aimed != nullptr)
	{
		BarLayout bar;
		ImVec2 base;
		Vector3 world;
		if (DrawHealthBar(tuning, drawList, camera, aimed, bar, base, world))
		{
			// ---- ④ ダメージ数字（累計）：バーの左上。0 の時は、出さない ----
			const int comboDamage = aimed->GetDamageComboTotal();
			if (comboDamage > 0)
			{
				DamageNumber* number = FindShowing(aimed);
				if (number == nullptr)
				{
					DamageNumber created;
					created.bot = aimed;
					created.phase = DamageNumberPhase::Showing;
					s_damageNumbers.push_back(created);
					number = &s_damageNumbers.back();
				}

				// 今の位置・大きさ・数字を控える（視点が外れた・倒された時に、ここから消える動きを始めるため）
				number->value = comboDamage;
				number->headshot = aimed->IsLastHitHeadshot();
				number->anchor = world;
				LayoutDamageNumber(tuning, bar, base, comboDamage, number->fontSize, number->offset);
				number->needsLayout = false;
			}
		}
	}

	// ---- ⑤ ダメージ数字を描く ----
	for (DamageNumber& number : s_damageNumbers)
	{
		ImVec2 base;
		float depth = 0.0f;
		if (!ProjectToScreen(camera, number.anchor, base, depth))
		{
			continue;
		}
		if (number.needsLayout)
		{
			// 倒された時・的に当たった時に、初めて（または、数字が変わった時に）作った数字：その時の距離で、バーと同じ形を求めて、位置と大きさを決める
			const BarLayout bar = ComputeBarLayout(tuning, base, depth);
			if (number.centered)
			{
				LayoutCenteredNumber(tuning, bar, number.value, number.fontSize, number.offset);
			}
			else
			{
				LayoutDamageNumber(tuning, bar, base, number.value, number.fontSize, number.offset);
			}
			number.needsLayout = false;
		}

		float alpha = 1.0f;
		float rise = 0.0f;
		if (number.phase == DamageNumberPhase::Fading)
		{
			// 上へ動きながら、薄くなる（0.5秒で、文字1つ分）
			const float progress = (std::min)(number.timer / DAMAGE_NUMBER_FADE_SECONDS, 1.0f);
			alpha = 1.0f - progress;
			rise = number.fontSize * DAMAGE_NUMBER_FADE_RISE * progress;
		}

		char text[16];
		snprintf(text, sizeof(text), "%d", number.value);
		const ImVec4& rgb = number.headshot ? DAMAGE_NUMBER_HEADSHOT_COLOR : DAMAGE_NUMBER_COLOR;
		const ImU32 color = IM_COL32(static_cast<int>(rgb.x), static_cast<int>(rgb.y), static_cast<int>(rgb.z), static_cast<int>(255.0f * alpha));
		const float shadow = DAMAGE_NUMBER_SHADOW * (number.fontSize / (std::max)(tuning.damageNumberSize, 0.01f));
		MenuUI::DrawTextShadow(drawList, MenuUI::FontKind::Heading, number.fontSize,
			ImVec2(base.x + number.offset.x, base.y + number.offset.y - rise), color, text, shadow);
	}
}

void EnemyHealthBar::NotifyKilled(const EnemyBot* bot)
{
	// 倒された Bot の数字は、その場に残す（Holding）。「戻す時間」がたったら、上へ消える
	// ※ 倒した時の、最後の累計にする（とどめの1発も含む）
	DamageNumber* number = FindShowing(bot);
	if (number == nullptr)
	{
		// まだ数字が出ていなかった（視点が合っていなかった、または、累計が戻った後の1発で倒した）時は、ここで作る。
		// 位置と大きさは、次の描画で、その時の距離から決める（needsLayout）
		if (bot == nullptr || bot->GetDamageComboTotal() <= 0)
		{
			return;
		}
		DamageNumber created;
		created.anchor = bot->GetHealthBarPosition(EnemyBotTuning::Get().healthBarAboveHead);
		created.needsLayout = true;
		s_damageNumbers.push_back(created);
		number = &s_damageNumbers.back();
	}
	{
		number->value = bot->GetDamageComboTotal();
		number->headshot = bot->IsLastHitHeadshot();	// とどめの1発の色
		number->phase = DamageNumberPhase::Holding;
		number->timer = 0.0f;
		number->bot = nullptr;
	}
}

void EnemyHealthBar::NotifyTargetHit(const TargetBoard* target, const Vector3& anchor, int amount, bool headshot)
{
	if (target == nullptr || amount <= 0)
	{
		return;
	}

	// その的の、残っている（Holding）数字があれば、累計を足す。なければ、新しく作る
	DamageNumber* number = nullptr;
	for (DamageNumber& candidate : s_damageNumbers)
	{
		if (candidate.target == target && candidate.phase == DamageNumberPhase::Holding)
		{
			number = &candidate;
			break;
		}
	}
	if (number == nullptr)
	{
		DamageNumber created;
		created.target = target;
		created.centered = true;
		created.phase = DamageNumberPhase::Holding;
		created.anchor = anchor;
		s_damageNumbers.push_back(created);
		number = &s_damageNumbers.back();
	}
	number->value += amount;
	number->headshot = headshot;	// 色は、一番新しい命中に合わせる（Bot と同じ）
	number->timer = 0.0f;			// 最後に当ててからの時間を、数え直す
	number->needsLayout = true;		// 数字が変わったので、位置と大きさを、次の描画で決め直す
}

void EnemyHealthBar::NotifyRemoved(const EnemyBot* bot)
{
	// 倒されずに、一覧から外れた Bot（シーンの終わりなど）：その Bot を指したままにしない。その場から上へ消える
	DamageNumber* number = FindShowing(bot);
	if (number != nullptr)
	{
		number->phase = DamageNumberPhase::Fading;
		number->timer = 0.0f;
		number->bot = nullptr;
	}
}

void EnemyHealthBar::Clear()
{
	s_damageNumbers.clear();
}
