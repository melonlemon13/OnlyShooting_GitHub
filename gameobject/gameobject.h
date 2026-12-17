#pragma once
#include <cstdint>

#include	"../system/commontypes.h"	
#include	"../system/transform.h"

class GameObject {
public:
	GameObject() = default;

	virtual ~GameObject() = default;
	virtual void Update(uint64_t delta) = 0;
	virtual void Draw(uint64_t delta) = 0;

	// 半透明のエフェクトなど、ステージ（床・壁）まで含めて全部描き終わった「後」に描きたい物用。
	// ※ 半透明物は奥行きを書き込まないため、後から描かれるステージに上書きされてしまう。
	//   それを避けるため、シーンの描画の最後（SceneBase::Draw）に全オブジェクト分まとめて呼ばれる。
	//   既定は何もしない（必要なオブジェクトだけoverrideする）
	virtual void DrawLate(uint64_t delta) { (void)delta; }

	// ビューモデル（一人称の腕・銃など）を描きたい物用。DrawLate()よりさらに後、シーンの描画の
	// 一番最後に呼ばれる。ここで深度をクリアして描くので、これより後に呼ばれる描画は
	// ステージとの奥行き判定ができなくなる。そのため、他のエフェクトのDrawLate()より後に回している。
	// 既定は何もしない（Playerだけがoverrideする）
	virtual void DrawViewModel(uint64_t delta) { (void)delta; }

	virtual void Initialize() = 0;
	virtual void Finalize() = 0;

	SRT GetSRT() const {
		return m_SRT;
	}

	void	SetSRT(const SRT& srt) {
		m_SRT = srt;
	}

	void	SetPosition(const Vector3& pos) {
		m_SRT.pos = pos;
	}

	void Destroy() { m_Destroyed = true; }
	bool IsDestroyed() const { return m_Destroyed; }

	void SetActive(bool active) { m_Active = active; }
	bool IsActive() const { return m_Active; }

protected:
	bool m_Active = true;
	bool	m_Destroyed = false;
	SRT		m_SRT{};
};

