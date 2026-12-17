#include "WeaponTuningPanel.h"
#include "TuningWidgets.h"

#include <algorithm>	// std::min / std::max（反動パターン2D図のスケール計算）
#include <cmath>		// fabsf
#include <cstdio>		// snprintf
#include <filesystem>	// UTF-8 のパス（__FILE__）を、日本語を含んだまま開くため
#include <fstream>		// Apply All To Source Code：武器のヘッダー／.cpp 自身の読み書き用
#include <iterator>		// std::istreambuf_iterator（ファイル全体を文字列へ読み込むため）
#include <string>

using namespace TuningWidgets;

namespace
{
	constexpr float PI_F = 3.14159265358979f;
	constexpr float R2D  = 180.0f / PI_F;	// ラジアン → 度
	constexpr float D2R  = PI_F / 180.0f;	// 度 → ラジアン

	// ---------------------------------------------------------------------------------
	// ソース書き換えのヘルパー（Pistol.cpp にあったものを、武器の名前を受け取る形にした）
	// ---------------------------------------------------------------------------------

	// literal に一致する箇所のうち、直後（空白・改行を挟んでよい）に followChar が続く
	// 最初の出現位置を返す。関数「定義」そのものだけを狙い撃ちするための判定で、
	// これが無いと、説明コメントの中でたまたま同じ文字列（例："Pistol::Pistol()"）に
	// 触れているだけの箇所を、誤って本物の定義と間違えてしまう
	size_t FindCodeOccurrence(const std::string& fileContent, const std::string& literal, char followChar)
	{
		size_t searchFrom = 0;
		for (;;)
		{
			size_t pos = fileContent.find(literal, searchFrom);
			if (pos == std::string::npos) { return std::string::npos; }

			size_t afterLiteral = pos + literal.size();
			size_t nonSpace = fileContent.find_first_not_of(" \t\r\n", afterLiteral);
			if (nonSpace != std::string::npos && fileContent[nonSpace] == followChar)
			{
				return pos;
			}
			searchFrom = pos + 1;	// 一致はしたが定義ではなかったので、その次から探し直す
		}
	}

	// コンストラクタ本体の範囲 [begin, end) を返す。見つからなければ false（何も書き換えない）
	// ※ コンストラクタの次に「void <クラス名>::LoadTuningFromFile()」が来る並びを前提にしている
	bool FindCtorRange(const std::string& fileContent, const std::string& className, size_t& begin, size_t& end)
	{
		begin = FindCodeOccurrence(fileContent, className + "::" + className + "()", '{');
		if (begin == std::string::npos) { return false; }

		end = FindCodeOccurrence(fileContent, "void " + className + "::LoadTuningFromFile()", '{');
		return end != std::string::npos && end > begin;
	}

	// コンストラクタ範囲内で「memberName = 値;」という形の行を探し、値の部分だけを
	// newValueText に書き換える（末尾のコメントはそのまま残る）。見つからなければ
	// false を返し、fileContent はいっさい変更しない
	bool ReplaceCtorMemberValue(std::string& fileContent, const std::string& className,
	                            const std::string& memberName, const std::string& newValueText)
	{
		size_t begin = 0, end = 0;
		if (!FindCtorRange(fileContent, className, begin, end)) { return false; }

		size_t markerPos = fileContent.find(memberName, begin);
		if (markerPos == std::string::npos || markerPos >= end) { return false; }

		size_t eqPos = fileContent.find('=', markerPos);
		if (eqPos == std::string::npos || eqPos >= end) { return false; }

		size_t semiPos = fileContent.find(';', eqPos);
		if (semiPos == std::string::npos || semiPos >= end) { return false; }

		fileContent.replace(eqPos + 1, semiPos - (eqPos + 1), " " + newValueText + " ");
		return true;
	}

	// openBracePos（'{'の位置）に対応する、深さを数えた上での閉じ'}'の位置を返す。
	// ※ patternDeg[]の中身は { pitch, yaw } という入れ子の{}を持つ配列なので、単純に
	//   最初に見つかった'}'を使うと、配列全体の閉じではなく1個目の要素の閉じを
	//   誤って掴んでしまう（実際にこれが原因で配列が壊れる不具合があった）
	size_t FindMatchingCloseBrace(const std::string& fileContent, size_t openBracePos)
	{
		int depth = 0;
		for (size_t i = openBracePos; i < fileContent.size(); ++i)
		{
			if (fileContent[i] == '{') { ++depth; }
			else if (fileContent[i] == '}')
			{
				--depth;
				if (depth == 0) { return i; }
			}
		}
		return std::string::npos;
	}

	// コンストラクタ範囲内の反動パターン配列（patternDeg[]）の中身を、profileの現在値で丸ごと書き直す
	bool ReplaceCtorPatternArray(std::string& fileContent, const std::string& className,
	                             const WeaponRecoilProfile& profile)
	{
		size_t begin = 0, end = 0;
		if (!FindCtorRange(fileContent, className, begin, end)) { return false; }

		size_t arrayPos = fileContent.find("const RecoilPatternPoint patternDeg[] =", begin);
		if (arrayPos == std::string::npos || arrayPos >= end) { return false; }

		size_t openBrace = fileContent.find('{', arrayPos);
		if (openBrace == std::string::npos || openBrace >= end) { return false; }

		size_t closeBrace = FindMatchingCloseBrace(fileContent, openBrace);
		if (closeBrace == std::string::npos || closeBrace >= end) { return false; }

		// ファイルの改行（CRLF か LF）に、合わせる。LF 固定にすると、CRLF のファイルに、LF が混ざってしまう
		const std::string eol = (fileContent.find("\r\n") != std::string::npos) ? "\r\n" : "\n";
		std::string newBody = eol;
		for (int i = 0; i < profile.patternCount; ++i)
		{
			char line[64];
			snprintf(line, sizeof(line), "\t\t\t{ %.2ff, %.2ff },",
				profile.pattern[i].pitch * R2D, profile.pattern[i].yaw * R2D);
			newBody += line;
			newBody += eol;
		}
		newBody += "\t\t";

		fileContent.replace(openBrace + 1, closeBrace - (openBrace + 1), newBody);
		return true;
	}

	// 武器のヘッダー（メンバ初期化子）を書き換えるヘルパー。
	// ※ 各メンバは「Vector3 m_Xxx{ ... };」のように1箇所だけ宣言されている。
	//   ゲッターの中に「return m_Xxx;」のように名前だけが再び出てくるので、単純に
	//   メンバ名だけを探すと誤検出する。型名込みの宣言そのもの（例:"Vector3 m_GunOffsetPos{"）を
	//   目印にすることで、宣言行だけを確実に見つける。

	// declMarker（末尾が必ず'{'）を探し、続く{ と }の間の3値を書き換える
	bool ReplaceHeaderVector3(std::string& fileContent, const std::string& declMarker, const Vector3& value, int decimals)
	{
		size_t markerPos = fileContent.find(declMarker);
		if (markerPos == std::string::npos) { return false; }

		size_t bracePos = markerPos + declMarker.size() - 1;	// declMarkerの末尾の'{'の位置
		size_t closeBrace = fileContent.find('}', bracePos);
		if (closeBrace == std::string::npos) { return false; }

		char valueBuf[128];
		snprintf(valueBuf, sizeof(valueBuf), " %.*ff, %.*ff, %.*ff ",
			decimals, value.x, decimals, value.y, decimals, value.z);

		fileContent.replace(bracePos + 1, closeBrace - (bracePos + 1), valueBuf);
		return true;
	}

	// memberName（例 "m_SlideReturnTime"）を探し、"= 値;" の値の部分だけを書き換える。
	// ※ 単純にmemberNameだけを探すと、宣言より前にある説明コメントの中で偶然同じ変数名に
	//   触れているだけの箇所を、誤って本物の宣言と間違えてしまう。直後（空白を挟んでよい）に'='が続く箇所だけを
	//   本物の宣言とみなすことで、これを防ぐ
	bool ReplaceHeaderScalar(std::string& fileContent, const std::string& memberName, const std::string& newValueText)
	{
		size_t markerPos = FindCodeOccurrence(fileContent, memberName, '=');
		if (markerPos == std::string::npos) { return false; }

		size_t eqPos = fileContent.find('=', markerPos);
		if (eqPos == std::string::npos) { return false; }

		size_t semiPos = fileContent.find(';', eqPos);
		if (semiPos == std::string::npos) { return false; }

		fileContent.replace(eqPos + 1, semiPos - (eqPos + 1), " " + newValueText + " ");
		return true;
	}

	// ---------------------------------------------------------------------------------
	// 表の1行の扱い
	// ---------------------------------------------------------------------------------

	bool IsVec(const TuningItem& it)
	{
		return it.kind == TuningItem::Kind::Vec3 || it.kind == TuningItem::Kind::Vec3Degrees;
	}

	// その行の値が入っている先頭アドレスと、float の個数
	const float* ItemValues(const TuningItem& it, int& count)
	{
		if (IsVec(it)) { count = 3; return &it.vec->x; }
		count = 1;
		return it.scalar;
	}

	// ---------------------------------------------------------------------------------
	// 「最後にセーブした値」の扱い
	//   ・ini を読み込んだ時と、ini へ書いた時に、その時点の値を、行ごとに覚える
	//   ・ベース（比べる相手・戻す先）は、セーブ済みならセーブした値、無ければソースの初期値
	// ---------------------------------------------------------------------------------

	// 今の値を、「最後にセーブした値」として覚える
	void RememberSaved(TuningItem& it)
	{
		if (IsVec(it)) { it.savedVec = *it.vec; }
		else           { it.savedScalar = *it.scalar; }
		it.hasSaved = true;
	}

	// 行の値を、ベース（セーブ済みならセーブした値、無ければソースの初期値）へ戻す
	void ResetToSaved(TuningItem& it)
	{
		if (IsVec(it)) { *it.vec    = it.hasSaved ? it.savedVec    : it.defaultVec; }
		else           { *it.scalar = it.hasSaved ? it.savedScalar : it.defaultScalar; }
	}

	// 今の値が、ベースと違うか（違えば、行に "changed" の目印を出す）
	bool IsChanged(const TuningItem& it)
	{
		if (IsVec(it))
		{
			const Vector3& base = it.hasSaved ? it.savedVec : it.defaultVec;
			return it.vec->x != base.x || it.vec->y != base.y || it.vec->z != base.z;
		}
		const float base = it.hasSaved ? it.savedScalar : it.defaultScalar;
		return *it.scalar != base;
	}

	// 見出し（グループ）の中に、changed の行があるか（見出しに "*" を付けるのに使う）
	bool GroupChanged(const TuningGroup& g)
	{
		for (const TuningItem& it : g.items)
		{
			if (IsChanged(it)) { return true; }
		}
		return false;
	}

	bool AnyGroupChanged(const std::vector<TuningGroup>& groups)
	{
		for (const TuningGroup& g : groups)
		{
			if (GroupChanged(g)) { return true; }
		}
		return false;
	}

	// グループの全行を、「最後にセーブした値」として覚える
	void RememberGroups(std::vector<TuningGroup>& groups)
	{
		for (TuningGroup& g : groups)
		{
			for (TuningItem& it : g.items) { RememberSaved(it); }
		}
	}

	// グループの全行を、ベースへ戻す
	void ResetGroupsToSaved(std::vector<TuningGroup>& groups)
	{
		for (TuningGroup& g : groups)
		{
			for (TuningItem& it : g.items) { ResetToSaved(it); }
		}
	}

	// 反動パターン（点数と各点）を、「最後にセーブした値」として覚える
	void RememberPattern(WeaponTuningDesc& d)
	{
		if (!d.recoil) { return; }
		d.savedPatternCount = d.recoil->patternCount;
		d.savedPattern      = d.recoil->pattern;
		d.hasSavedPattern   = true;
	}

	// 反動パターンが、ベース（セーブ済みならセーブした値、無ければソースの初期値）と違うか
	bool IsPatternChanged(const WeaponTuningDesc& d)
	{
		if (!d.recoil || !d.recoilDefaults) { return false; }

		const int  baseCount = d.hasSavedPattern ? d.savedPatternCount : d.recoilDefaults->patternCount;
		const auto& base     = d.hasSavedPattern ? d.savedPattern       : d.recoilDefaults->pattern;
		if (d.recoil->patternCount != baseCount) { return true; }

		for (int i = 0; i < baseCount; ++i)
		{
			if (d.recoil->pattern[i].pitch != base[i].pitch || d.recoil->pattern[i].yaw != base[i].yaw) { return true; }
		}
		return false;
	}

	// 反動パターンを、ベースへ戻す
	void ResetPatternToSaved(WeaponTuningDesc& d)
	{
		if (!d.recoil || !d.recoilDefaults) { return; }
		d.recoil->patternCount = d.hasSavedPattern ? d.savedPatternCount : d.recoilDefaults->patternCount;
		d.recoil->pattern      = d.hasSavedPattern ? d.savedPattern       : d.recoilDefaults->pattern;
	}

	// 今選んでいる武器の、全行と反動パターンを、ベースへ戻す（"Reset all to saved" 用）
	// ※ int の値（Hide Subset など）は、変更のたびに武器側が ini へ保存するので、戻す対象に入れない
	void ResetAllToSaved(WeaponTuningDesc& d)
	{
		ResetGroupsToSaved(d.groups);
		ResetGroupsToSaved(d.recoilGroups);
		ResetPatternToSaved(d);
	}

	// 1行分の Save/Remove/Reset to saved の要求を、反映する
	// ※ Save が成功したら、その値を「最後にセーブした値」として覚える。Remove が成功したら、「セーブ済み」を外す
	void ApplyAction(WeaponTuningDesc& d, TuneAction action, TuningItem& it)
	{
		if (action == TuneAction::None) { return; }

		if (action == TuneAction::SaveToFile)
		{
			int count = 0;
			const float* v = ItemValues(it, count);
			d.io->SetFloats(it.key.c_str(), v, count);
			if (d.io->Save(d.iniPath.c_str())) { RememberSaved(it); }
		}
		else if (action == TuneAction::RemoveFromFile)
		{
			d.io->Remove(it.key.c_str());
			if (d.io->Save(d.iniPath.c_str())) { it.hasSaved = false; }
		}
		else if (action == TuneAction::ResetToSaved)
		{
			ResetToSaved(it);
		}
	}

	// 表の1行を、ドラッグ入力として描く
	void DrawItem(WeaponTuningDesc& d, TuningItem& it)
	{
		RowMark mark;
		mark.inFile  = d.io->HasKey(it.key.c_str());
		mark.changed = IsChanged(it);
		mark.tip     = it.tooltip.empty() ? nullptr : it.tooltip.c_str();
		TuneAction action = TuneAction::None;

		switch (it.kind)
		{
		case TuningItem::Kind::Vec3:
			action = DragVec3(it.label.c_str(), *it.vec, it.defaultVec, mark, it.step, it.format.c_str());
			break;
		case TuningItem::Kind::Vec3Degrees:
			action = DragVec3Degrees(it.label.c_str(), *it.vec, it.defaultVec, mark, it.step);
			break;
		case TuningItem::Kind::Scalar:
			action = DragScalar(it.label.c_str(), *it.scalar, it.defaultScalar, mark,
			                    it.step, it.minValue, it.maxValue, it.format.c_str());
			break;
		case TuningItem::Kind::ScalarDegrees:
			action = DragScalarDegrees(it.label.c_str(), *it.scalar, it.defaultScalar, mark, it.step);
			break;
		}

		ApplyAction(d, action, it);
	}

	// 見出し＋行のかたまりを描く
	void DrawGroup(WeaponTuningDesc& d, TuningGroup& g)
	{
		if (g.spacingBefore) { ImGui::Spacing(); }

		// 見出しがある時は、折りたためる見出し（起動時は閉じている）にして、中身は、開いている間だけ描く。
		// ※ ID は「見出し＋武器名」。武器ごとに、同じ名前の見出し（Hipfire kick など）が、別々に開閉できるようにするため
		if (!g.title.empty())
		{
			// 変更のある行があれば、見出しの名前の後ろに "*" を付ける（閉じたままでも、気づけるように）。
			// ※ ImGui の ID は "###" 以降だけで決まるので、"*" が付いたり消えたりしても、開閉の状態は保たれる
			const std::string headerLabel = g.title + (GroupChanged(g) ? " *" : "") + "###Hdr" + d.name + "_" + g.title;
			if (g.disabledTitle) { ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled)); }
			const bool open = ImGui::CollapsingHeader(headerLabel.c_str());
			if (g.disabledTitle) { ImGui::PopStyleColor(); }
			if (!open) { return; }
		}

		if (g.pre) { g.pre(); }
		for (TuningItem& it : g.items) { DrawItem(d, it); }
		if (g.post) { g.post(); }
	}

	// 結果メッセージ（[OK]／[FAIL]...）を、色つきで出す
	void DrawMessage(const std::string& message)
	{
		if (message.empty()) { return; }
		const bool failed = !message.starts_with("[OK]");
		ImGui::TextColored(failed ? ImVec4(1.0f, 0.4f, 0.4f, 1.0f) : ImVec4(0.4f, 1.0f, 0.4f, 1.0f),
			"%s", message.c_str());
	}

	// "1.2345f" の形の文字列
	std::string FloatLiteral(float value, int decimals)
	{
		char buf[64];
		snprintf(buf, sizeof(buf), "%.*ff", decimals, value);
		return buf;
	}

	// UTF-8 の文字列（/utf-8 でコンパイルした __FILE__）を、ファイルを開くためのパスにする（12/1）
	// ※ std::string のまま ifstream / ofstream へ渡すと、Windows は Shift-JIS として読むため、
	//   フォルダ名の日本語（壁の当たり判定⑤ など）が別の文字になり、開けなかった
	std::filesystem::path Utf8ToPath(const std::string& utf8)
	{
		return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
	}

	// ファイル全体を文字列へ読み込む（読めなければ false）
	bool ReadWholeFile(const std::string& path, std::string& out)
	{
		std::ifstream ifs(Utf8ToPath(path), std::ios::binary);
		if (!ifs) { return false; }
		out.assign((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
		return true;
	}

	// 文字列をファイルへ書き出す（成功で true）
	bool WriteWholeFile(const std::string& path, const std::string& content)
	{
		std::ofstream ofs(Utf8ToPath(path), std::ios::binary | std::ios::trunc);
		if (!ofs) { return false; }
		ofs.write(content.data(), static_cast<std::streamsize>(content.size()));
		return true;
	}

	// 表の全ての行（オフセット系）を、ini へ書く（Save all 用）
	void StoreAllOffsets(WeaponTuningDesc& d)
	{
		for (const TuningGroup& g : d.groups)
		{
			for (const TuningItem& it : g.items)
			{
				int count = 0;
				const float* v = ItemValues(it, count);
				d.io->SetFloats(it.key.c_str(), v, count);
			}
		}
		for (const TuningInt& ti : d.ints)
		{
			if (!ti.saveWithAll) { continue; }
			float f = static_cast<float>(*ti.value);
			d.io->SetFloats(ti.key.c_str(), &f, 1);
		}
	}

	// 反動の全ての行とパターンを、ini へ書く（Save recoil 用）
	void StoreAllRecoil(WeaponTuningDesc& d)
	{
		for (const TuningGroup& g : d.recoilGroups)
		{
			for (const TuningItem& it : g.items)
			{
				int count = 0;
				const float* v = ItemValues(it, count);
				d.io->SetFloats(it.key.c_str(), v, count);
			}
		}

		const WeaponRecoilProfile& p = *d.recoil;
		float countF = static_cast<float>(p.patternCount);
		d.io->SetFloats(d.recoilPatternCountKey.c_str(), &countF, 1);

		float flat[RECOIL_PATTERN_MAX * 2];
		for (int i = 0; i < p.patternCount; ++i)
		{
			flat[i * 2]     = p.pattern[i].pitch;
			flat[i * 2 + 1] = p.pattern[i].yaw;
		}
		d.io->SetFloats(d.recoilPatternKey.c_str(), flat, p.patternCount * 2);
	}

	// 今選んでいる武器の、位置系・反動系・パターンを、まとめて ini へ書く（"Save all to file" 用）。
	// 成功したら、それらを「最後にセーブした値」として覚える。失敗なら、何も覚えない
	bool SaveWholeWeapon(WeaponTuningDesc& d)
	{
		StoreAllOffsets(d);
		if (d.recoil) { StoreAllRecoil(d); }

		if (!d.io->Save(d.iniPath.c_str())) { return false; }

		RememberGroups(d.groups);
		RememberGroups(d.recoilGroups);
		RememberPattern(d);
		return true;
	}

	// 「Apply All To Source Code」の、ヘッダー側。1つでも対応する行が見つからなければ、何も書き込まない
	// effectsOnly が true なら、「射撃の演出」の見出し（effectsPage）の行だけを書き換える（int の値は、対象外）
	std::string ApplyToHeader(const WeaponTuningDesc& d, bool effectsOnly = false)
	{
		std::string cppPath = d.cppPath;
		size_t slashPos = cppPath.find_last_of("/\\");
		std::string headerPath = (slashPos == std::string::npos)
			? d.headerName : cppPath.substr(0, slashPos + 1) + d.headerName;

		std::string content;
		if (!ReadWholeFile(headerPath, content))
		{
			return "[失敗] 開けませんでした: " + d.headerName + " (" + headerPath + ")";
		}

		bool ok = true;
		for (const TuningGroup& g : d.groups)
		{
			if (effectsOnly && !g.effectsPage) { continue; }
			for (const TuningItem& it : g.items)
			{
				if (!ok) { break; }
				if (it.source != TuningItem::Source::Header) { continue; }

				if (IsVec(it))
				{
					ok = ReplaceHeaderVector3(content, "Vector3 " + it.member + "{", *it.vec, it.decimals);
				}
				else
				{
					ok = ReplaceHeaderScalar(content, it.member, FloatLiteral(*it.scalar, it.decimals));
				}
			}
		}

		// int の値（隠す部品の番号など）も、現在値を、ヘッダーの初期値へ書く（member が空の行は、対象外）
		for (const TuningInt& ti : d.ints)
		{
			if (effectsOnly) { break; }
			if (!ok) { break; }
			if (ti.member.empty()) { continue; }
			ok = ReplaceHeaderScalar(content, ti.member, std::to_string(*ti.value));
		}

		if (!ok)
		{
			return "[中止] " + d.headerName + " に、書き換える行が見つかりませんでした（何も書き込んでいません）";
		}
		if (!WriteWholeFile(headerPath, content))
		{
			return "[失敗] 書き込めませんでした: " + d.headerName;
		}
		return "[OK] 書き込みました: " + d.headerName;
	}

	// 「Apply All To Source Code」の、.cpp（コンストラクタの反動プロファイル）側
	std::string ApplyToCtor(const WeaponTuningDesc& d)
	{
		const std::string cppName = d.className + ".cpp";

		std::string content;
		if (!ReadWholeFile(d.cppPath, content))
		{
			return "[失敗] 開けませんでした: " + cppName;
		}

		bool ok = true;
		for (const TuningGroup& g : d.recoilGroups)
		{
			for (const TuningItem& it : g.items)
			{
				if (!ok) { break; }
				if (it.source != TuningItem::Source::Ctor) { continue; }

				if (it.kind == TuningItem::Kind::ScalarDegrees)
				{
					// ラジアンの値を「度 * D2R」の形（既存の書式と同じ）で書き込む
					ok = ReplaceCtorMemberValue(content, d.className, it.member,
						FloatLiteral(*it.scalar * R2D, it.decimals) + " * D2R");
				}
				else
				{
					ok = ReplaceCtorMemberValue(content, d.className, it.member,
						FloatLiteral(*it.scalar, it.decimals));
				}
			}
		}

		if (ok)
		{
			ok = ReplaceCtorPatternArray(content, d.className, *d.recoil);
		}

		if (!ok)
		{
			return "[中止] " + cppName + " に、書き換える行が見つかりませんでした（何も書き込んでいません）";
		}
		if (!WriteWholeFile(d.cppPath, content))
		{
			return "[失敗] 書き込めませんでした: " + cppName;
		}
		return "[OK] 書き込みました: " + cppName + "。ビルドし直してください";
	}
}

namespace WeaponTuningPanel
{
	WeaponTuningIO& SharedIO()
	{
		static WeaponTuningIO s_io;
		return s_io;
	}

	void LoadFromFile(WeaponTuningDesc& d)
	{
		if (!d.io->Load(d.iniPath.c_str()))
		{
			// ファイルが無い（初回起動など）ならソースの初期値のまま。何もしない
			return;
		}

		// ini に値があった行は、その値を「最後にセーブした値」としても覚える
		auto loadItem = [&](TuningItem& it)
		{
			bool loaded = false;
			if (IsVec(it))
			{
				float v[3];
				if (d.io->GetFloats(it.key.c_str(), v, 3))
				{
					*it.vec = Vector3(v[0], v[1], v[2]);
					loaded = true;
				}
				else if (it.allowScalarFallback)
				{
					// 旧フォーマット（1値のみ）で保存されている場合は、その値を全軸へ入れる（後方互換）
					float s;
					if (d.io->GetFloats(it.key.c_str(), &s, 1)) { *it.vec = Vector3(s, s, s); loaded = true; }
				}
			}
			else
			{
				float f;
				if (d.io->GetFloats(it.key.c_str(), &f, 1)) { *it.scalar = f; loaded = true; }
			}
			if (loaded) { RememberSaved(it); }
		};

		for (TuningGroup& g : d.groups)       { for (TuningItem& it : g.items) { loadItem(it); } }
		for (TuningGroup& g : d.recoilGroups) { for (TuningItem& it : g.items) { loadItem(it); } }

		for (TuningInt& ti : d.ints)
		{
			float f;
			if (d.io->GetFloats(ti.key.c_str(), &f, 1)) { *ti.value = static_cast<int>(f); }
		}

		// パターン：先に点数を読み、その 2倍 の float 列を pattern[] へ流し込む
		if (d.recoil)
		{
			float countF;
			if (d.io->GetFloats(d.recoilPatternCountKey.c_str(), &countF, 1))
			{
				int count = static_cast<int>(countF);
				if (count < 0)                  { count = 0; }
				if (count > RECOIL_PATTERN_MAX) { count = RECOIL_PATTERN_MAX; }

				float flat[RECOIL_PATTERN_MAX * 2];
				if (count > 0 && d.io->GetFloats(d.recoilPatternKey.c_str(), flat, count * 2))
				{
					d.recoil->patternCount = count;
					for (int i = 0; i < count; ++i)
					{
						d.recoil->pattern[i] = RecoilPatternPoint{ flat[i * 2], flat[i * 2 + 1] };
					}
					RememberPattern(d);	// 読み込んだパターンを、「最後にセーブした値」としても覚える
				}
			}
		}
	}

	bool SaveAllOffsets(WeaponTuningDesc& d)
	{
		// 位置系の全行だけを書く（反動は含まない）。成功したら、その行を「最後にセーブした値」として覚える
		StoreAllOffsets(d);
		if (!d.io->Save(d.iniPath.c_str())) { return false; }
		RememberGroups(d.groups);
		return true;
	}

	void RememberDerivedValues(WeaponTuningDesc& d)
	{
		for (std::vector<TuningGroup>* groups : { &d.groups, &d.recoilGroups })
		{
			for (TuningGroup& g : *groups)
			{
				for (TuningItem& it : g.items)
				{
					if (!it.hasSaved && IsChanged(it)) { RememberSaved(it); }
				}
			}
		}
	}

	void DrawOffsets(WeaponTuningDesc& d)
	{
		// ※ 各行はドラッグでスクラブ／クリックで直接数値入力。
		//   右クリック → Reset to saved（最後にセーブした値へ。セーブ済みでなければ、ソース初期値へ）
		//            ／ Reset to source default（ソース初期値へ戻す）
		//            ／ Save to file（この行だけ ini に保存。次回起動から復元）
		//            ／ Remove from file（この行をファイルから削除）
		//   緑の "saved" は、ini にある行で、今の値も同じ。橙の "changed" は、セーブした値（無ければソース初期値）と違う行。
		//   回転(Rot)行は度数で表示・編集し、内部はラジアンのまま保持する。

		ImGui::TextDisabled("%s: %d 個の値を読み込み済み", d.iniPath.c_str(), d.io->Count());
		ImGui::Separator();

		for (TuningGroup& g : d.groups)
		{
			if (g.effectsPage) { continue; }	// マズルフラッシュなどは、「射撃の演出」のページにある
			DrawGroup(d, g);
		}

		ImGui::Spacing();

		const std::string idSuffix = "##" + d.name;

		// ---- 今選んでいる武器の、全行（位置系・反動系・パターン）を、まとめて ini へ保存する ----
		// ※ 1行ずつ右クリック → Save to file しなくても、この1回で今の全値が次回起動から復元される
		static std::string s_saveAllMessage;
		if (ImGui::Button(("全部をファイルへ保存" + idSuffix).c_str()))
		{
			s_saveAllMessage = SaveWholeWeapon(d)
				? "[OK] 保存しました: " + d.iniPath
				: "[失敗] 保存できませんでした: " + d.iniPath;
		}

		// ---- 全行（位置系・反動系・パターン）を、最後にセーブした値へ戻す ----
		// ※ セーブしていない行は、ソースの初期値へ戻る。int の値（Hide Subset など）は、対象外
		ImGui::SameLine();
		if (ImGui::Button(("全部をセーブした値へ戻す" + idSuffix).c_str()))
		{
			ResetAllToSaved(d);
			s_saveAllMessage = "[OK] " + d.name + " を、セーブした値へ戻しました";
		}
		DrawMessage(s_saveAllMessage);
	}

	void DrawGlobal(WeaponTuningDesc& d)
	{
		ImGui::TextDisabled("%s: %d 個の値を読み込み済み", d.iniPath.c_str(), d.io->Count());
		ImGui::Separator();

		for (TuningGroup& g : d.groups)
		{
			if (g.effectsPage) { continue; }	// 弾道などは、「射撃の演出」のページにある
			DrawGroup(d, g);
		}

		ImGui::Spacing();

		// ---- 保存・リセット・ソースへの書き込み（この「全体設定」の分だけ）----
		static std::string s_globalMessage;
		const std::string idSuffix = "##" + d.name;

		if (ImGui::Button(("全部をファイルへ保存" + idSuffix).c_str()))
		{
			s_globalMessage = SaveWholeWeapon(d)
				? "[OK] 保存しました: " + d.iniPath
				: "[失敗] 保存できませんでした: " + d.iniPath;
		}

		ImGui::SameLine();
		if (ImGui::Button(("全部をセーブした値へ戻す" + idSuffix).c_str()))
		{
			ResetAllToSaved(d);
			s_globalMessage = "[OK] " + d.name + " を、セーブした値へ戻しました";
		}

		// 現在値を、ヘッダー（初期値の行）へ直接書き込む。Release・Submission は、この初期値で動く
		ImGui::SameLine();
		if (ImGui::Button(("全部をソースコードへ書き込む" + idSuffix).c_str()))
		{
			s_globalMessage = ApplyToHeader(d);
		}
		DrawMessage(s_globalMessage);
	}

	void DrawEffects(const std::vector<WeaponTuningDesc*>& descs)
	{
		// 「射撃の演出」：撃った時の見た目（マズルフラッシュ・弾道の光の筋）。値は、武器と全体設定が持つ表のまま。
		// 並べて出すだけで、保存先（weapon_tuning.ini のキー）も、ソースの書き込み先（各ヘッダー）も、今までと同じ
		ImGui::TextDisabled("撃った時の見た目（マズルフラッシュ・弾道の光の筋）をまとめたページ");
		ImGui::Separator();

		// 全体設定（弾道）→ 各武器（マズルフラッシュ）の順に出す
		for (int pass = 0; pass < 2; ++pass)
		{
			for (WeaponTuningDesc* d : descs)
			{
				if (d == nullptr) { continue; }
				const bool isGlobal = (d->className == "GlobalTuning");
				if ((pass == 0) != isGlobal) { continue; }
				for (TuningGroup& g : d->groups)
				{
					if (g.effectsPage) { DrawGroup(*d, g); }
				}
			}
		}

		ImGui::Spacing();

		// ---- 保存・リセット・ソースへの書き込み（この演出の見出しの行だけ）----
		static std::string s_effectsMessage;

		if (ImGui::Button("演出を、ファイルへ保存##Effects"))
		{
			bool ok = true;
			for (WeaponTuningDesc* d : descs)
			{
				if (d == nullptr) { continue; }
				for (const TuningGroup& g : d->groups)
				{
					if (!g.effectsPage) { continue; }
					for (const TuningItem& it : g.items)
					{
						int count = 0;
						const float* v = ItemValues(it, count);
						d->io->SetFloats(it.key.c_str(), v, count);
					}
				}
				ok = d->io->Save(d->iniPath.c_str()) && ok;
				for (TuningGroup& g : d->groups)
				{
					if (g.effectsPage) { for (TuningItem& it : g.items) { RememberSaved(it); } }
				}
			}
			s_effectsMessage = ok ? "[OK] 演出の値を、保存しました" : "[失敗] 保存できませんでした";
		}

		ImGui::SameLine();
		if (ImGui::Button("演出を、セーブした値へ戻す##Effects"))
		{
			for (WeaponTuningDesc* d : descs)
			{
				if (d == nullptr) { continue; }
				for (TuningGroup& g : d->groups)
				{
					if (g.effectsPage) { for (TuningItem& it : g.items) { ResetToSaved(it); } }
				}
			}
			s_effectsMessage = "[OK] 演出の値を、セーブした値へ戻しました";
		}

		// 現在値を、各ヘッダー（初期値の行）へ書き込む。演出の行だけ（武器の他の値は、書き換えない）
		ImGui::SameLine();
		if (ImGui::Button("演出を、ソースコードへ書き込む##Effects"))
		{
			s_effectsMessage.clear();
			for (WeaponTuningDesc* d : descs)
			{
				if (d == nullptr) { continue; }
				s_effectsMessage += ApplyToHeader(*d, true) + "\n";
			}
		}
		DrawMessage(s_effectsMessage);
	}

	void DrawRecoil(WeaponTuningDesc& d, int liveShotIndex)
	{
		// ※ オフセットの調整パネルの中に、閉じた見出しとして出す。
		//   反動は普段いじらないので、開いた時だけ中身を描く。
		if (!d.recoil)
		{
			return;
		}

		// 反動の行かパターンに、changed があれば、見出しに "*" を付ける（ID は "###" 以降で固定）
		const bool recoilChanged = AnyGroupChanged(d.recoilGroups) || IsPatternChanged(d);
		const std::string recoilHeader = std::string("反動の設定") + (recoilChanged ? " *" : "") + "###RecoilProfile" + d.name;
		if (!ImGui::CollapsingHeader(recoilHeader.c_str()))
		{
			return;
		}

		WeaponRecoilProfile& profile = *d.recoil;
		const WeaponRecoilProfile& defaults = *d.recoilDefaults;

		// liveShotIndex は「次に何発目のキックを適用するか」を指す添字（未発射なら0）。
		// 「直近に適用されたキック」＝表示・ハイライトしたい点は、その1つ前（liveShotIndex - 1）。
		// 未発射（liveShotIndex <= 0）の間は、まだどの点も適用されていない＝原点のまま。
		const int lastAppliedIdx =
			(liveShotIndex <= 0) ? -1 :
			((liveShotIndex < profile.patternCount) ? (liveShotIndex - 1) : (profile.patternCount - 1));

		// ---- ビューモデル反動の1発ぶんのキック（腰撃ち／ADS 独立）・拡散（右クリックで Reset / Save to file）----
		for (TuningGroup& g : d.recoilGroups)
		{
			DrawGroup(d, g);
		}

		ImGui::Spacing();

		// ---- パターン点数 ----
		const std::string idSuffix = "##" + d.name;

		// 点数と、各点の編集は、折りたためる見出しの中へ（点が多いと、縦に長くなるため）
		const std::string patternHeader = std::string("スプレーパターン（連射の軌道）") + (IsPatternChanged(d) ? " *" : "") + "###Pattern" + d.name;
		if (ImGui::CollapsingHeader(patternHeader.c_str()))
		{
			int patternCount = profile.patternCount;
			if (DragInt("パターンの点数##Recoil", patternCount, 1, RECOIL_PATTERN_MAX))
			{
				// 増えた分は直前の点をコピーして埋める（急に 0,0 が挟まらないように）
				for (int i = profile.patternCount; i < patternCount; ++i)
				{
					profile.pattern[i] = (i > 0) ? profile.pattern[i - 1] : RecoilPatternPoint{};
				}
				profile.patternCount = patternCount;
			}

			// ---- パターン各点（度で表示・編集、内部はラジアン）----
			// ※ pattern[i] は「連射 i 発目に、この点の分だけカメラを動かす」相対量。累積した軌道は下の図で見る。
			for (int i = 0; i < profile.patternCount; ++i)
			{
				float pd[2] = { profile.pattern[i].pitch * R2D, profile.pattern[i].yaw * R2D };
				char label[64];
				snprintf(label, sizeof(label), "%2d発目（上下/左右・度）##Recoil%d", i, i);
				if (ImGui::DragFloat2(label, pd, 0.02f, -20.0f, 20.0f, "%.2f"))
				{
					profile.pattern[i] = RecoilPatternPoint{ pd[0] * D2R, pd[1] * D2R };
				}
				if (i == lastAppliedIdx)
				{
					ImGui::SameLine();
					ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "<- 今ここ");
				}
			}
		}

		ImGui::Spacing();

		// ---- パターン全体の Reset / 保存 ----
		// パターンの戻し先は2つ：ソースの初期値（default）／最後にセーブした値（saved。セーブ済みでなければ、ソースの初期値）
		if (ImGui::Button("パターンをソースの初期値へ##Recoil"))
		{
			profile.patternCount = defaults.patternCount;
			profile.pattern      = defaults.pattern;
		}
		ImGui::SameLine();
		if (ImGui::Button("パターンをセーブした値へ##Recoil"))
		{
			ResetPatternToSaved(d);
		}
		ImGui::SameLine();
		if (ImGui::Button("反動をファイルへ保存##Recoil"))
		{
			StoreAllRecoil(d);
			if (d.io->Save(d.iniPath.c_str()))
			{
				RememberGroups(d.recoilGroups);
				RememberPattern(d);
			}
		}

		// ---- 現在値をまとめて、ヘッダー（オフセット・スライド系）と .cpp（反動プロファイル）へ直接書き込む ----
		// ※ ファイルごとに、対応する行が1つでも見つからなければそのファイルには一切書き込まない
		//   （部分的に化けるのを防ぐため）。結果はファイルごとにボタン直下へ表示する
		static std::string s_applyHeaderMessage;
		static std::string s_applyCtorMessage;
		ImGui::SameLine();
		if (ImGui::Button(("全部をソースコードへ書き込む" + idSuffix).c_str()))
		{
			s_applyHeaderMessage = ApplyToHeader(d);
			s_applyCtorMessage   = ApplyToCtor(d);
		}
		DrawMessage(s_applyHeaderMessage);
		DrawMessage(s_applyCtorMessage);

		ImGui::Spacing();

		// ---- 2D パターン図（折りたためる見出しの中）----
		if (!ImGui::CollapsingHeader(("スプレーの軌道図（2D）" + idSuffix + "Path").c_str()))
		{
			return;
		}

		// ※ pattern を頭から足し込んだ累積軌道を描く。原点（撃ち始め）を下寄せ中央、pitch+ を上、yaw+ を右。
		ImGui::Text("スプレーの軌道（上＝上向き、右＝右向き）");

		const ImVec2 canvasSize(240.0f, 300.0f);
		const ImVec2 p0 = ImGui::GetCursorScreenPos();
		ImGui::InvisibleButton("##RecoilCanvas", canvasSize);	// 領域を確保（v1 はドラッグ編集なし）

		ImDrawList* dl = ImGui::GetWindowDrawList();
		const ImVec2 p1(p0.x + canvasSize.x, p0.y + canvasSize.y);
		dl->AddRectFilled(p0, p1, IM_COL32(18, 18, 22, 255));
		dl->AddRect(p0, p1, IM_COL32(90, 90, 100, 255));

		// 累積軌道と、収めるためのスケールを求める
		float cumP[RECOIL_PATTERN_MAX];
		float cumY[RECOIL_PATTERN_MAX];
		float accP = 0.0f;
		float accY = 0.0f;
		float maxAbs = 0.00001f;
		for (int i = 0; i < profile.patternCount; ++i)
		{
			accP += profile.pattern[i].pitch;
			accY += profile.pattern[i].yaw;
			cumP[i] = accP;
			cumY[i] = accY;
			maxAbs = std::max(maxAbs, std::max(fabsf(accP), fabsf(accY)));
		}

		// 原点は下から10%、横は中央。縦は上へ80%、横は±45% に maxAbs が収まるスケールの小さい方
		const ImVec2 origin(p0.x + canvasSize.x * 0.5f, p0.y + canvasSize.y * 0.90f);
		const float scale = std::min((canvasSize.y * 0.80f) / maxAbs,
		                             (canvasSize.x * 0.45f) / maxAbs);

		auto toScreen = [&](float pitchRad, float yawRad) -> ImVec2
		{
			return ImVec2(origin.x + yawRad * scale, origin.y - pitchRad * scale);
		};

		// 十字の目安線
		dl->AddLine(ImVec2(origin.x, p0.y), ImVec2(origin.x, p1.y), IM_COL32(55, 55, 65, 255));
		dl->AddLine(ImVec2(p0.x, origin.y), ImVec2(p1.x, origin.y), IM_COL32(55, 55, 65, 255));

		// 折れ線＋各発の点
		// ※ 原点（赤／未発射ならここが「今」）は lastAppliedIdx == -1 の時だけ緑にする
		ImVec2 prev = toScreen(0.0f, 0.0f);
		const bool originIsLive = (lastAppliedIdx < 0);
		dl->AddCircleFilled(prev, originIsLive ? 5.0f : 3.0f,
			originIsLive ? IM_COL32(80, 255, 80, 255) : IM_COL32(210, 80, 80, 255));	// 撃ち始めの位置
		for (int i = 0; i < profile.patternCount; ++i)
		{
			const ImVec2 cur = toScreen(cumP[i], cumY[i]);
			dl->AddLine(prev, cur, IM_COL32(220, 180, 60, 255), 1.5f);

			// 「直近に適用されたキック」をハイライト（パターン末尾を超えたら最後の点で光らせる）
			const bool isLive = (i == lastAppliedIdx);
			dl->AddCircleFilled(cur, isLive ? 5.0f : 3.0f,
				isLive ? IM_COL32(80, 255, 80, 255) : IM_COL32(220, 180, 60, 255));

			prev = cur;
		}
	}
}
