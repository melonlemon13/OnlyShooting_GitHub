#pragma once

#include <array>
#include <functional>
#include <string>
#include <vector>

#include "CommonTypes.h"
#include "WeaponRecoilProfile.h"
#include "WeaponTuningIO.h"

/**
 * @file WeaponTuningDesc.h
 * @brief 武器が「調整パネルに出したい値」を、共通パネルへ渡すための表（データ）の型
 * @details
 *   以前は、調整パネルの描画・ini の読み書き・ソースへの書き戻しを、武器クラス（Pistol）自身が持っていた。
 *   武器が増えるたびに同じ約1000行を写すことになるため、
 *   「武器は、調整したい値の一覧（この表）を作って渡すだけ」「描画・保存・読み込みは、共通の
 *   WeaponTuningPanel が、表を見て行う」という形に分けた。
 *
 *   表の中の値は、武器クラスのメンバへのポインタ。武器クラスのメンバが動く（コピー・ムーブ）と
 *   ポインタが無効になるので、表を持つ武器は、生成した場所から動かさないこと（unique_ptr で持つ前提）。
 */

// 調整パネルの1行（1つの値）
struct TuningItem
{
	enum class Kind
	{
		Vec3,			// Vector3（そのまま表示・編集）
		Vec3Degrees,	// Vector3（内部はラジアン。度で表示・編集）
		Scalar,			// float 1つ
		ScalarDegrees,	// float 1つ（内部はラジアン。度で表示・編集）
	};

	// 「Apply All To Source Code」（全部をソースコードへ書き込む）で、ソースのどこを書き換えるか
	enum class Source
	{
		None,		// 書き換えない
		Header,		// 武器のヘッダー（メンバの初期化子）
		Ctor,		// 武器の .cpp のコンストラクタ（例：m_RecoilProfile.vmKickUpHip = ...;）
	};

	Kind  kind = Kind::Scalar;
	std::string label;			// 表示名。"##" 以降は ImGui の識別子（例："Gun Pos##Pistol"）
	std::string key;			// weapon_tuning.ini のキー（例："pistol.gunOffsetPos"）

	Vector3* vec = nullptr;		// Vec3 系の時の対象
	Vector3  defaultVec{ 0.0f, 0.0f, 0.0f };
	float*   scalar = nullptr;	// Scalar 系の時の対象
	float    defaultScalar = 0.0f;

	float step = 0.001f;		// 1pxドラッグあたりの変化量（度系は「度」）
	float minValue = 0.0f;		// Scalar のみ。min >= max ならクランプ無し
	float maxValue = 0.0f;
	std::string format = "%.3f";

	Source source = Source::None;
	std::string member;			// Header：メンバ名（"m_GunOffsetPos"）／ Ctor：式の左辺（"m_RecoilProfile.vmKickUpHip"）
	int decimals = 4;			// ソースへ書く時の小数の桁数

	bool allowScalarFallback = false;	// 読込時、旧形式（1値だけ）で保存されていたら、全軸へ入れる（Scope Scale用）

	// ---- 最後にセーブした値（ini を読み込んだ時と、ini へ書いた時に、パネルが更新する）----
	// ※ 「Reset to saved」の戻し先と、「changed」の目印の比べる相手。hasSaved が false の間は、ソースの初期値（default〜）が、その役を持つ
	bool    hasSaved = false;
	Vector3 savedVec{ 0.0f, 0.0f, 0.0f };
	float   savedScalar = 0.0f;

	// カーソルを乗せた時に出す、短い説明（空なら出さない）。MakeScalar(...).Tip("...") の形で、続けて書ける
	std::string tooltip;
	TuningItem& Tip(const char* text)
	{
		tooltip = text;
		return *this;
	}

	// ---- 作成用の補助（現在の値を「Resetの戻し先」として控える）----
	static TuningItem MakeVec3(const char* label, const char* key, Vector3& v, float step, const char* format,
	                           const char* headerMember, int decimals)
	{
		TuningItem t;
		t.kind = Kind::Vec3;
		t.label = label;
		t.key = key;
		t.vec = &v;
		t.defaultVec = v;
		t.step = step;
		t.format = format;
		t.source = headerMember ? Source::Header : Source::None;
		t.member = headerMember ? headerMember : "";
		t.decimals = decimals;
		return t;
	}

	static TuningItem MakeVec3Degrees(const char* label, const char* key, Vector3& v, float stepDeg,
	                                  const char* headerMember, int decimals)
	{
		TuningItem t = MakeVec3(label, key, v, stepDeg, "%.1f", headerMember, decimals);
		t.kind = Kind::Vec3Degrees;
		return t;
	}

	static TuningItem MakeScalar(const char* label, const char* key, float& v, float defaultValue,
	                             float step, float minValue, float maxValue, const char* format,
	                             Source source, const char* member, int decimals)
	{
		TuningItem t;
		t.kind = Kind::Scalar;
		t.label = label;
		t.key = key;
		t.scalar = &v;
		t.defaultScalar = defaultValue;
		t.step = step;
		t.minValue = minValue;
		t.maxValue = maxValue;
		t.format = format;
		t.source = source;
		t.member = member ? member : "";
		t.decimals = decimals;
		return t;
	}

	static TuningItem MakeScalarDegrees(const char* label, const char* key, float& v, float defaultRadians,
	                                    float stepDeg, Source source, const char* member, int decimals)
	{
		TuningItem t = MakeScalar(label, key, v, defaultRadians, stepDeg, 0.0f, 0.0f, "%.2f", source, member, decimals);
		t.kind = Kind::ScalarDegrees;
		return t;
	}
};

// 見出しでまとめた、行のかたまり
struct TuningGroup
{
	std::string title;					// 見出し（空なら出さない）
	bool disabledTitle = false;			// true なら、薄い文字（TextDisabled）で出す
	bool spacingBefore = false;			// 見出しの前に、すき間を空ける
	bool effectsPage = false;			// true なら、武器・全体設定のページではなく、「射撃の演出」のページに出す（マズルフラッシュ・弾道など）
	std::vector<TuningItem> items;
	std::function<void()> pre;			// 見出しの直後、行より前に出す独自の表示（例：スライドのサブセット選択）
	std::function<void()> post;			// 行の後に出す独自の表示
};

// int 1つ（ini には float 1つとして保存する）。表示は、武器側の独自の描画で行う
struct TuningInt
{
	std::string key;
	int* value = nullptr;
	bool saveWithAll = true;			// 「Save all to file」で、一緒に保存するか
	std::string member;				// 「全部をソースコードへ書き込む」で、初期値を書き換えるヘッダーのメンバ名（例："m_ScopeHiddenSubset"）。空なら、書き込まない
};

// 武器1挺ぶんの、調整パネルの情報
struct WeaponTuningDesc
{
	std::string name;			// 表示名（"Pistol"）
	std::string className;		// ソース書き換えで、コンストラクタ（Pistol::Pistol()）を探す名前
	std::string cppPath;		// 武器の .cpp の絶対パス（__FILE__ を渡す。ヘッダーの場所もここから決める）
	std::string headerName;		// 武器のヘッダーのファイル名（"Pistol.h"）
	std::string iniPath;		// 調整値のファイル（"weapon_tuning.ini"）
	WeaponTuningIO* io = nullptr;

	std::vector<TuningGroup> groups;		// オフセット・スライド・マズルなど
	std::vector<TuningInt> ints;			// int の値（サブセット番号など）

	// 反動プロファイル
	WeaponRecoilProfile* recoil = nullptr;
	const WeaponRecoilProfile* recoilDefaults = nullptr;
	std::vector<TuningGroup> recoilGroups;	// 反動の1発ぶんのキック・拡散など（スカラー）
	std::string recoilPatternCountKey;		// "pistol.recoilPatternCount"
	std::string recoilPatternKey;			// "pistol.recoilPattern"

	// 反動パターンの、最後にセーブした値（hasSavedPattern が false の間は、recoilDefaults のパターンが、その役を持つ）
	bool hasSavedPattern = false;
	int  savedPatternCount = 0;
	std::array<RecoilPatternPoint, RECOIL_PATTERN_MAX> savedPattern{};
};
