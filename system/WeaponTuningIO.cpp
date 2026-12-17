#include "WeaponTuningIO.h"

#include <fstream>
#include <cstdlib>	// strtof
#include <cstdio>	// snprintf

namespace
{
	// 文字列の前後の空白（スペース・タブ・改行・復帰）を取り除く
	std::string Trim(const std::string& s)
	{
		const char* whitespace = " \t\r\n";
		size_t begin = s.find_first_not_of(whitespace);
		if (begin == std::string::npos)
		{
			return "";
		}
		size_t end = s.find_last_not_of(whitespace);
		return s.substr(begin, end - begin + 1);
	}
}

bool WeaponTuningIO::Load(const char* path)
{
	m_lines.clear();

	std::ifstream file(path);
	if (!file)
	{
		// ファイルが無いのは初回起動では普通のこと。呼び出し側で false を見て何もしない想定
		return false;
	}

	std::string line;
	while (std::getline(file, line))
	{
		line = Trim(line);

		// 空行・コメント行は飛ばす
		if (line.empty() || line[0] == '#')
		{
			continue;
		}

		size_t eq = line.find('=');
		if (eq == std::string::npos)
		{
			continue;
		}

		std::string key = Trim(line.substr(0, eq));
		std::string value = Trim(line.substr(eq + 1));
		if (key.empty())
		{
			continue;
		}

		m_lines[key] = value;
	}

	return true;
}

bool WeaponTuningIO::Save(const char* path) const
{
	std::ofstream file(path, std::ios::trunc);
	if (!file)
	{
		return false;
	}

	file << "# weapon_tuning.ini : 武器調整値の一時保存ファイル（自動生成）\n";
	file << "# ImGuiパネルの行ごとの右クリック > Save to file / Remove from file で編集される。\n";
	file << "# 良い値が固まったら「全部をソースコードへ書き込む」でソースへ反映し、このファイルは削除してよい。\n";
	file << "# 回転値はラジアン（ソースの初期化子と同じ表記）。\n";

	for (const auto& entry : m_lines)
	{
		file << entry.first << '=' << entry.second << '\n';
	}

	return file.good();
}

bool WeaponTuningIO::HasKey(const char* key) const
{
	return m_lines.find(key) != m_lines.end();
}

bool WeaponTuningIO::GetFloats(const char* key, float* out, int count) const
{
	auto it = m_lines.find(key);
	if (it == m_lines.end())
	{
		return false;
	}

	// "v0,v1,v2" を順に parse する。個数がちょうど count でなければ失敗扱い
	const std::string& value = it->second;
	size_t pos = 0;
	for (int i = 0; i < count; ++i)
	{
		if (pos >= value.size())
		{
			return false;	// 値が足りない
		}

		const char* head = value.c_str() + pos;
		char* end = nullptr;
		float parsed = std::strtof(head, &end);
		if (end == head)
		{
			return false;	// 数値として読めなかった
		}

		out[i] = parsed;
		pos += static_cast<size_t>(end - head);

		// 次の区切り「,」まで読み飛ばす
		while (pos < value.size() && (value[pos] == ',' || value[pos] == ' '))
		{
			++pos;
		}
	}

	// count 個読んだあとに、まだ数値が残っていたら個数過多として失敗扱い
	if (pos < value.size())
	{
		return false;
	}

	return true;
}

void WeaponTuningIO::SetFloats(const char* key, const float* values, int count)
{
	std::string joined;
	char buf[64];
	for (int i = 0; i < count; ++i)
	{
		snprintf(buf, sizeof(buf), "%.6f", values[i]);
		if (i > 0)
		{
			joined += ',';
		}
		joined += buf;
	}
	m_lines[key] = joined;
}

void WeaponTuningIO::Remove(const char* key)
{
	m_lines.erase(key);
}
