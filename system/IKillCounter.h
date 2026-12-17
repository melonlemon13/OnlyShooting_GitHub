#pragma once

class IKillCounter
{
public:
	virtual ~IKillCounter() = default;

	// Botを撃破したときに呼ばれる
	virtual void AddKillCount() = 0;
};