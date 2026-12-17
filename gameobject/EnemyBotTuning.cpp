#include "EnemyBotTuning.h"
#include "../system/WeaponTuningPanel.h"

#include <utility>	// std::move

namespace
{
	constexpr const char* TUNING_FILE = "weapon_tuning.ini";

	// 1行を足す（普通の数値）。「Resetの戻し先」は、足した時点の値（＝ソースの初期値）
	void AddRow(TuningGroup& g, const char* label, const char* key, float& value, const char* member,
	            float step, float vmin, float vmax, const char* format, int decimals, const char* tip)
	{
		g.items.push_back(TuningItem::MakeScalar(label, key, value, value, step, vmin, vmax, format,
			TuningItem::Source::Header, member, decimals).Tip(tip));
	}

	// 値と表を、1組だけ持つ（最初に Get / GetDesc が呼ばれた時に作り、ini を読み込む）
	struct State
	{
		EnemyBotTuningValues values;
		WeaponTuningDesc desc;

		State()
		{
			EnemyBotTuningValues& v = values;

			desc.name = "Bot";
			desc.className = "EnemyBotTuning";
			desc.cppPath = __FILE__;		// コンパイル時の絶対パス。ヘッダーの場所も、ここから決まる
			desc.headerName = "EnemyBotTuning.h";
			desc.iniPath = TUNING_FILE;
			desc.io = &WeaponTuningPanel::SharedIO();

			{
				TuningGroup g;
				g.title = "Bot - 体力";
				AddRow(g, "最大 HP##Bot", "bot.maxHp", v.botMaxHp, "botMaxHp",
					1.0f, 1.0f, 10000.0f, "%.0f", 1,
					"Bot の最大 HP（整数に丸めて使う）。変えると、今いる Bot にも、すぐ効く（変えた瞬間に、新しい最大 HP の満タンに戻る）。体力バーの割合も、この値で計算する");
				desc.groups.push_back(std::move(g));
			}
			{
				TuningGroup g;
				g.title = "Bot - 動き";
				AddRow(g, "動ける範囲（m）##Bot", "bot.strafeRange", v.botStrafeRange, "botStrafeRange",
					0.05f, 0.0f, 20.0f, "%.2f", 2,
					"動く Bot（WeaponTest の Bot）が、中心から左右へ動ける距離。切り返す位置は、片道ごとに、中心の反対側の 0〜この距離から、ランダムに選ぶ。変えると、次に選ぶ位置から効く");
				// ※ 下の2行は、全体設定（「全体 - 敵の動き」）から移した。ini のキーは、そのまま
				AddRow(g, "左右に動く速さ（m/秒）##Bot", "global.enemyStrafe.speed", v.enemyStrafeSpeed, "enemyStrafeSpeed",
					0.05f, 0.1f, 20.0f, "%.2f", 2,
					"動く Bot（WeaponTest の Bot）が、左右に動く時の、一定の速さ。切り返す位置の手前で減速して止まり、反対へ加速する。横歩きの動きは、この速さの時に 100%（遅いほど、待機の姿勢と混ざる）");
				AddRow(g, "加速・減速の時間（秒）##Bot", "global.enemyStrafe.accelSeconds", v.enemyStrafeAccelSeconds, "enemyStrafeAccelSeconds",
					0.01f, 0.01f, 3.0f, "%.2f", 2,
					"止まった状態から、一定の速さまで加速する時間。切り返す前の減速も、同じ時間。短いほど、素早く切り返す。片道が短くて、一定の速さに届かない時は、その前に減速を始める");
				AddRow(g, "横歩きが合う速さ（m/秒）##Bot", "bot.strafeAnimMatchSpeed", v.botStrafeAnimMatchSpeed, "botStrafeAnimMatchSpeed",
					0.01f, 0.1f, 10.0f, "%.2f", 2,
					"横歩きの動きを、そのままの速さ（1倍）で再生した時に合う、移動の速さ。再生の速さは「動く速さ ÷ この値」。小さくすると、足を速く動かす。素材を調べた値は約1.67（地面についた足が下がる速さ）");
				desc.groups.push_back(std::move(g));
			}
			{
				TuningGroup g;
				g.title = "Bot - 被弾";
				AddRow(g, "使う範囲の始め（秒）##Bot", "bot.hit.rangeStart", v.botHitRangeStart, "botHitRangeStart",
					0.01f, 0.0f, 4.6f, "%.2f", 2,
					"被弾の反応に使う、素材（Getting Hit、全部で約4.6秒）の中の、始めの時間。0.5〜1.1秒は、両腕が横へ跳ねるところ。1.1秒より後は、体を大きく前に折る");
				AddRow(g, "使う範囲の終わり（秒）##Bot", "bot.hit.rangeEnd", v.botHitRangeEnd, "botHitRangeEnd",
					0.01f, 0.0f, 4.6f, "%.2f", 2,
					"使う範囲の、終わりの時間。始めより小さいと、反応しない");
				AddRow(g, "再生の速さ（倍）##Bot", "bot.hit.playbackSpeed", v.botHitPlaybackSpeed, "botHitPlaybackSpeed",
					0.01f, 0.1f, 5.0f, "%.2f", 2,
					"被弾の動きを再生する速さ。反応の長さは「（終わり − 始め）÷ この値」。速くすると、短く鋭い反応になる");
				AddRow(g, "混ぜる割合（0〜1）##Bot", "bot.hit.blendMax", v.botHitBlendMax, "botHitBlendMax",
					0.01f, 0.0f, 1.0f, "%.2f", 2,
					"一番強い時に、被弾の姿勢を、どれだけ混ぜるか。1 で、被弾の姿勢そのもの。体全体で混ぜるので、歩いている時は、大きいほど、足が止まって滑って見える");
				AddRow(g, "混ぜ始めの時間（秒）##Bot", "bot.hit.fadeInSeconds", v.botHitFadeInSeconds, "botHitFadeInSeconds",
					0.01f, 0.0f, 2.0f, "%.2f", 2,
					"当たってから、一番強い割合になるまでの時間。0 で、当たった瞬間に一番強くなる");
				AddRow(g, "戻りの時間（秒）##Bot", "bot.hit.fadeOutSeconds", v.botHitFadeOutSeconds, "botHitFadeOutSeconds",
					0.01f, 0.0f, 2.0f, "%.2f", 2,
					"反応の最後の、この時間で、割合を 0（待機・横歩きの姿勢）へ戻す。反応の長さの中に含む。戻り切るまでは、当たっても、次の反応を始めない");
				desc.groups.push_back(std::move(g));
			}
			{
				TuningGroup g;
				g.title = "Bot - 倒れる";
				AddRow(g, "使う範囲の始め（秒）##BotDeath", "bot.death.rangeStart", v.botDeathRangeStart, "botDeathRangeStart",
					0.01f, 0.0f, 4.6f, "%.2f", 2,
					"倒れる動きに使う、素材（Dying Backwards、全部で約4.6秒）の中の、始めの時間。0〜0.5秒は、立ったまま");
				AddRow(g, "使う範囲の終わり（秒）##BotDeath", "bot.death.rangeEnd", v.botDeathRangeEnd, "botDeathRangeEnd",
					0.01f, 0.0f, 4.6f, "%.2f", 2,
					"使う範囲の、終わりの時間。ここまで再生したら、Bot は消える。2.2秒ごろに床に着き、2.6秒より後は、横たわったまま");
				AddRow(g, "再生の速さ（倍）##BotDeath", "bot.death.playbackSpeed", v.botDeathPlaybackSpeed, "botDeathPlaybackSpeed",
					0.01f, 0.1f, 5.0f, "%.2f", 2,
					"倒れる動きを再生する速さ。倒れる長さは「（終わり − 始め）÷ この値」。倒れ終わると、消える");
				AddRow(g, "切り替えの時間（秒）##BotDeath", "bot.death.blendSeconds", v.botDeathBlendSeconds, "botDeathBlendSeconds",
					0.01f, 0.0f, 2.0f, "%.2f", 2,
					"倒された瞬間の姿勢（待機・横歩き・被弾を混ぜたもの）から、倒れる動きへ移るのにかける時間。0 で、すぐ切り替わる");
				desc.groups.push_back(std::move(g));
			}
			{
				// 当たり判定の形は、動きの骨に合わせて動く（12/1）。ここで変えるのは、太さ（半径）だけ
				TuningGroup g;
				g.title = "Bot - 当たり判定";
				AddRow(g, "頭の半径（m）##BotHitbox", "bot.hitbox.headRadius", v.botHitboxHeadRadius, "botHitboxHeadRadius",
					0.005f, 0.01f, 0.5f, "%.3f", 3,
					"頭の球の半径。中心は、頭の骨から、首→頭の向きへ 0.075m 先（頭の骨は、頭の付け根にあるため）。当たるとヘッドショット");
				AddRow(g, "胴の半径（m）##BotHitbox", "bot.hitbox.bodyRadius", v.botHitboxBodyRadius, "botHitboxBodyRadius",
					0.005f, 0.01f, 0.5f, "%.3f", 3,
					"胴のカプセル（腰の骨〜胸の骨。体が傾けば傾く）の半径。大きくしすぎると、上の丸みが頭の球にもぐる");
				AddRow(g, "上腕の半径（m）##BotHitbox", "bot.hitbox.upperArmRadius", v.botHitboxUpperArmRadius, "botHitboxUpperArmRadius",
					0.005f, 0.01f, 0.3f, "%.3f", 3,
					"上腕のカプセル（肩〜肘、左右）の半径。当たると、胴と同じ扱い");
				AddRow(g, "前腕の半径（m）##BotHitbox", "bot.hitbox.foreArmRadius", v.botHitboxForeArmRadius, "botHitboxForeArmRadius",
					0.005f, 0.01f, 0.3f, "%.3f", 3,
					"前腕のカプセル（肘〜手首、左右）の半径。当たると、胴と同じ扱い。手のひらは、入らない");
				AddRow(g, "太ももの半径（m）##BotHitbox", "bot.hitbox.thighRadius", v.botHitboxThighRadius, "botHitboxThighRadius",
					0.005f, 0.01f, 0.3f, "%.3f", 3,
					"太もものカプセル（足の付け根〜膝、左右）の半径。当たると、足の扱い");
				AddRow(g, "すねの半径（m）##BotHitbox", "bot.hitbox.shinRadius", v.botHitboxShinRadius, "botHitboxShinRadius",
					0.005f, 0.01f, 0.3f, "%.3f", 3,
					"すねのカプセル（膝〜足首、左右）の半径。当たると、足の扱い。足先は、入らない");
				desc.groups.push_back(std::move(g));
			}
			{
				// ※ このグループは、全体設定（「全体 - 敵の体力バー」）から移した。ini のキーは、そのまま
				TuningGroup g;
				g.title = "Bot - 体力バー";
				AddRow(g, "幅（ピクセル）##Bot", "global.healthBar.width", v.healthBarWidth, "healthBarWidth",
					1.0f, 20.0f, 600.0f, "%.0f", 1,
					"Bot の頭の上に出る体力バーの、基準の距離での幅。画面の高さ 1080 を基準にした値で、解像度が違うと、同じ割合で拡大・縮小する。Bot が基準の距離より遠いほど小さく、近いほど大きく出る（実際の遠近と同じ割合）");
				AddRow(g, "高さ（ピクセル）##Bot", "global.healthBar.height", v.healthBarHeight, "healthBarHeight",
					0.5f, 2.0f, 80.0f, "%.1f", 1,
					"体力バーの高さ");
				AddRow(g, "端の斜め（ピクセル）##Bot", "global.healthBar.slant", v.healthBarSlant, "healthBarSlant",
					0.5f, 0.0f, 60.0f, "%.1f", 1,
					"左右の端の斜め。上の辺を、下の辺より、この分だけ右へずらす。0 で、長方形");
				AddRow(g, "枠の太さ（ピクセル）##Bot", "global.healthBar.frame", v.healthBarFrame, "healthBarFrame",
					0.5f, 0.0f, 20.0f, "%.1f", 1,
					"バーを囲む、黒い枠の太さ。0 で、枠なし");
				AddRow(g, "頭の上の高さ（m）##Bot", "global.healthBar.aboveHead", v.healthBarAboveHead, "healthBarAboveHead",
					0.01f, -0.5f, 2.0f, "%.2f", 2,
					"Bot のモデルの頭のてっぺんから、さらに上へ上げて、バーを出す量。大きいほど、バーが高く出る");
				AddRow(g, "基準の距離（m）##Bot", "global.healthBar.referenceDistance", v.healthBarReferenceDistance, "healthBarReferenceDistance",
					0.5f, 1.0f, 100.0f, "%.1f", 1,
					"Bot がこの距離にいる時に、上の幅・高さ・端の斜め・枠の太さの大きさで出る。距離が2倍なら半分、半分なら2倍の大きさ（実際の遠近と同じ割合）。幅の下限・上限の範囲で止まる");
				AddRow(g, "幅の下限（ピクセル）##Bot", "global.healthBar.minWidth", v.healthBarMinWidth, "healthBarMinWidth",
					1.0f, 0.0f, 600.0f, "%.0f", 1,
					"Bot が遠くても、バーの幅を、これより小さくしない。高さ・端の斜め・枠の太さも、同じ割合で止まる（基本的に、同じ大きさで見せるため）");
				AddRow(g, "幅の上限（ピクセル）##Bot", "global.healthBar.maxWidth", v.healthBarMaxWidth, "healthBarMaxWidth",
					1.0f, 0.0f, 1200.0f, "%.0f", 1,
					"Bot が近くても、バーの幅を、これより大きくしない。高さ・端の斜め・枠の太さも、同じ割合で止まる。下限と同じ値にすると、完全に固定になる");
				AddRow(g, "ダメージ数字の大きさ（ピクセル）##Bot", "global.damageNumber.size", v.damageNumberSize, "damageNumberSize",
					0.5f, 4.0f, 120.0f, "%.1f", 1,
					"体力バーの左上に出る、累計のダメージの数字の大きさ（基準の距離での値）。バーと同じ割合で、距離に応じて変わる（幅の下限・上限で止まるのも同じ）");
				AddRow(g, "ダメージ数字を戻す時間（秒）##Bot", "global.damageNumber.resetSeconds", v.damageNumberResetSeconds, "damageNumberResetSeconds",
					0.05f, 0.1f, 30.0f, "%.2f", 2,
					"最後に当ててから、この時間がたつと、累計のダメージを 0 に戻す（数字は、上へ消える）。Bot を倒した時は、数字が、この時間だけその場に残ってから、上へ消える。リロードがこれより長いと、リロードを挟んだ時に 0 に戻る");
				desc.groups.push_back(std::move(g));
			}

			// ini に保存されている値があれば、読み込む（ソースの初期値は、Resetの戻し先として、上で控えてある）
			WeaponTuningPanel::LoadFromFile(desc);
		}
	};

	State& GetState()
	{
		static State s_state;
		return s_state;
	}
}

EnemyBotTuningValues& EnemyBotTuning::Get()
{
	return GetState().values;
}

WeaponTuningDesc& EnemyBotTuning::GetDesc()
{
	return GetState().desc;
}
