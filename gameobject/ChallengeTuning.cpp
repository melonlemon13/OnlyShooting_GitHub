#include "ChallengeTuning.h"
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
		ChallengeTuningValues values;
		WeaponTuningDesc desc;

		State()
		{
			ChallengeTuningValues& v = values;

			desc.name = "Challenge";
			desc.className = "ChallengeTuning";
			desc.cppPath = __FILE__;		// コンパイル時の絶対パス。ヘッダーの場所も、ここから決まる
			desc.headerName = "ChallengeTuning.h";
			desc.iniPath = TUNING_FILE;
			desc.io = &WeaponTuningPanel::SharedIO();

			{
				TuningGroup g;
				g.title = "チャレンジ - 共通";
				AddRow(g, "制限時間（秒）##Challenge", "challenge.timeLimit", v.challengeTimeLimit, "challengeTimeLimit",
					1.0f, 5.0f, 600.0f, "%.0f", 1,
					"最初の1発を撃ってから、結果が出るまでの時間。次に始めるチャレンジから効く。※ 短くしても長くしても、自己ベストは、同じ所に保存される");
				AddRow(g, "台を操作できる距離（m）##Challenge", "challenge.tableReach", v.challengeTableReach, "challengeTableReach",
					0.05f, 0.55f, 5.0f, "%.2f", 2,
					"台の端から、水平にこの距離より近いと、案内が出て、E キーで始める・やめることができる。※ 体の半径（0.5）より小さくはできない。大きくしすぎると、台から離れた所でも、始める・やめるが、できてしまう");
				AddRow(g, "結果を閉じられるまで（秒）##Challenge", "challenge.resultInputDelay", v.challengeResultInputDelay, "challengeResultInputDelay",
					0.05f, 0.0f, 10.0f, "%.2f", 2,
					"結果が出てから、この時間がたつまでは、閉じる操作を受け付けない（押していたキーで、すぐ閉じないように）");
				desc.groups.push_back(std::move(g));
			}
			{
				TuningGroup g;
				g.title = "チャレンジ - フリック";
				AddRow(g, "同時に有効な的の数##Scout", "challenge.scout.activeCount", v.scoutActiveCount, "scoutActiveCount",
					0.1f, 1.0f, 10.0f, "%.0f", 1,
					"同時に青くなっている（当てると点になる）的の数。整数に丸めて使う。次に始めるチャレンジから効く");
				AddRow(g, "台 X（m）##Scout", "challenge.scout.tableX", v.scoutTableX, "scoutTableX",
					0.05f, -40.0f, 40.0f, "%.2f", 2,
					"台の位置（ワールド座標）。始める時も、やめる時も、この台。台は、すぐに動く（的は動かない）。ギズモ（画面右上の小窓の「ギズモで台を動かす」）でも動かせる");
				AddRow(g, "台 Z（m）##Scout", "challenge.scout.tableZ", v.scoutTableZ, "scoutTableZ",
					0.05f, -23.0f, 23.0f, "%.2f", 2,
					"台の位置（ワールド座標）。台は、すぐに動く（的は動かない）");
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

ChallengeTuningValues& ChallengeTuning::Get()
{
	return GetState().values;
}

WeaponTuningDesc& ChallengeTuning::GetDesc()
{
	return GetState().desc;
}
