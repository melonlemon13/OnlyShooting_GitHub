#pragma once

#include <map>
#include <string>

/**
 * @file WeaponTuningIO.h
 * @brief 武器の調整値を "key=x,y,z" 形式のテキストファイルで保存・読み込みする簡易IO
 * @details
 *   動作確認中に ImGui で追い込んだ値を、次回起動時も引き継げるようにするためのもの。
 *   JSONライブラリは導入せず、1行 "key=数値[,数値...]" だけの自前フォーマットにしている。
 *     ・行頭が '#' の行と空行は無視する
 *     ・値は「,」区切りの float（回転はラジアンのまま。ソースの初期化子と同じ表記）
 *   「行ごとに Save / Remove」する運用のため、SetFloats / Remove は1キー単位で扱い、
 *   Save() で毎回ファイル全体を書き直す。
 *   ※良い値が固まったらソースの初期化子へ書き写す運用は変えない（このファイルは一時的なもの）
 */
class WeaponTuningIO
{
public:
	// ファイルを読み込む。存在しない/開けない場合は false（初回起動では正常に false）
	bool Load(const char* path);

	// 保持している全キーをファイルへ書き出す。成功で true
	bool Save(const char* path) const;

	// 指定キーが読み込み済みか
	bool HasKey(const char* key) const;

	// 読み込んでいるキーの数（＝ファイルから復元中の項目数）
	int Count() const { return static_cast<int>(m_lines.size()); }

	// 指定キーの値を count 個取り出す。キーが無い/個数が合わない場合は out を変えず false
	bool GetFloats(const char* key, float* out, int count) const;

	// 指定キーへ count 個の値をセットする（既存なら上書き）
	void SetFloats(const char* key, const float* values, int count);

	// 指定キーを削除する
	void Remove(const char* key);

private:
	// key -> "x,y,z" のような値文字列。ファイル出力を安定させるため順序付きmapにしている
	std::map<std::string, std::string> m_lines;
};
