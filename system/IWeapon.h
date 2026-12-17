#pragma once

#include	<cstdint>
#include	"CommonTypes.h"
#include	"WeaponRecoilProfile.h"
#include	"WeaponBobProfile.h"

class IObjectSpawner;
class CStaticMeshRenderer;
class FPSCamera;
class Arms;
struct WeaponTuningDesc;

class IWeapon
{
public:
	virtual ~IWeapon() = default;

	// 銃モデル（メッシュ・テクスチャ）を読み込む（生成後、最初に1回だけ呼ぶ）
	virtual void LoadModel() = 0;

	// この武器の腕（メッシュ・アニメーション状態）を取得する
	// ※ 腕のアニメーション（発砲・リロード）は武器ごとに違うので、武器が自分の腕を持つ。
	//   初期化は、LoadModel() の中で行うこと
	virtual Arms& GetArms() = 0;

	// 描画用に、読み込み済みの銃モデルのレンダラーを取得する
	virtual CStaticMeshRenderer& GetGunMeshRenderer() = 0;

	// リロードで動くマガジンのレンダラーを取得する（銃本体と同じワールド行列で描く）。持たない武器は、nullptr（11/24 追加）
	virtual CStaticMeshRenderer* GetMagazineMeshRenderer() { return nullptr; }

	// 銃モデルを、腕のボーン（hand_item_r）に対してどれだけ位置・回転補正するかを取得する
	// ※銃モデルごとにグリップの形状が異なるため、武器側が持つべき値
	virtual Vector3 GetGunOffsetPos() const = 0;
	virtual Vector3 GetGunOffsetRot() const = 0;

	// 銃モデルのグリップ位置・回転補正を設定する
	// ※ E-6：調整パネルのビューポートギズモ（ImGuizmo）からの書き込み用。
	//   スライダーのドラッグと同じく、メンバへ代入するだけで weapon_tuning.ini へは保存しない
	//   （保存は各行を右クリック → Save to file した時だけ）
	virtual void SetGunOffsetPos(const Vector3& pos) = 0;
	virtual void SetGunOffsetRot(const Vector3& rot) = 0;

	// 腕モデル自身の向き補正値（Pitch, Yaw, Roll。ラジアン）を取得・設定する
	// ※ FBXに焼き込まれた向きのズレを直す値。腕のアニメーションが武器ごとに別なので、武器が持つ（調整パネルの表に入れて、ini に保存する）
	//   Set は E-6：ビューポートギズモ（Arm 対象・Rotate）からの書き込み用。メンバ代入のみ（保存は、行の右クリックか Save all）
	virtual Vector3 GetArmRotationOffset() const = 0;
	virtual void SetArmRotationOffset(const Vector3& rot) = 0;

	// 銃モデルの縮尺補正値（X/Y/Z 個別）を取得・設定する
	// ※ 銃モデルは cm 単位で作られていることが多く、既定は約 0.01 倍。武器ごとにモデルの
	//   大きさが違うので武器側に持たせている。X/Y/Z を別々にできるのは縦横比の調整用。
	//   Set は E-6：ビューポートギズモの Scale ハンドルからの書き込み用（メンバ代入のみ、ini保存なし）
	virtual Vector3 GetGunScale() const = 0;
	virtual void SetGunScale(const Vector3& scale) = 0;

	// 腰撃ち時の、腕(ViewModel)全体の位置オフセットを取得する
	// ※(forwardOffset, rightOffset, upOffset)をVector3にまとめたもの。武器ごとに持つべき値
	virtual Vector3 GetHipfireOffset() const = 0;

	// 腰撃ち時の腕オフセットを設定する
	// ※ E-6：調整パネルのビューポートギズモ（Arm 対象）からの書き込み用。
	//   SetGunOffset* と同じくメンバ代入のみで weapon_tuning.ini へは保存しない
	virtual void SetHipfireOffset(const Vector3& offset) = 0;

	// ADS時の、腕(ViewModel)全体の位置オフセットを取得・設定する
	// ※腰撃ちとは別に持つ手動値。左右・上下は「Align sight to center」ボタンで
	//   一度自動計算した値を SetAdsArmOffset() で書き込み、そこから手で微調整する運用
	// ※ SetAdsArmOffset()は他のE-6書き込み用Setterと同じくメンバ代入のみ（ini保存はしない）。
	//   これはギズモのMoveから毎フレーム呼ばれるため、ここでファイル保存すると毎フレームの
	//   ディスクI/Oでフレームが詰まり、ドラッグ中に値が飛ぶ不具合の原因になっていた。
	//   Align実行時の保存は SaveAdsArmOffsetToFile() を別途呼んで行う
	virtual Vector3 GetAdsArmOffset() const = 0;
	virtual void SetAdsArmOffset(const Vector3& offset) = 0;

	// ADS時の、腕モデル自身の向き補正値（Pitch, Yaw, Roll。ラジアン）を取得・設定する
	// ※ 腰撃ちの GetArmRotationOffset() とは別に持つ値。ADS中は、こちらだけを使う（腰撃ちの値は使わない）。
	//   初期値は、腰撃ちの Arm Rot と同じ（見た目を変えないため）
	//   Set は、ビューポートギズモ（Arm 対象・Rotate・ADS中）からの書き込み用。メンバ代入のみ（保存は、行の右クリックか Save all）
	virtual Vector3 GetAdsArmRotationOffset() const = 0;
	virtual void SetAdsArmRotationOffset(const Vector3& rot) = 0;

	// 「Align sight to center」ボタンで確定した結果を、weapon_tuning.ini へ保存する
	// ※ Align の結果は、他の行（Gun Pos・Scope・ADS Gun Pos など）の値に依存するので、ADS Arm Offset と ADS Gun Rot だけでなく、
	//   調整パネルの全行を保存する（Save all と同じ）。保存し忘れた行があって、再起動でずれるのを防ぐため
	// ※ 未対応の武器は何もしなくてよいので、既定は空実装にしている
	virtual void SaveAdsArmOffsetToFile() {}

	// ADS時だけ、銃モデルのローカル変換に上乗せする位置・回転オフセットを取得する
	// ※銃の基本の向き(GetGunOffsetRot)は腰撃ち用に調整されているため、覗き込む向きに
	//   直すための追加分。初期値ゼロ＝ADS中も銃はそのまま
	virtual Vector3 GetAdsGunOffsetPos() const = 0;
	virtual Vector3 GetAdsGunOffsetRot() const = 0;

	// ADS時の銃の回転オフセットを設定する（ラジアン）
	// ※ 「Align sight to center」で、スコープの筒の向きを視線に合わせる時の書き込み用。メンバ代入のみ（保存は SaveAdsArmOffsetToFile）。
	//   光軸（下の GetScopeOpticalAxisLocal）を持たない武器は、何もしなくてよい
	virtual void SetAdsGunOffsetRot(const Vector3& rot) { (void)rot; }

	// スコープの光軸（筒の向き）を、スコープモデルのローカル座標の向きで取得する
	// ※ ADS時の Align で、この向きが視線（画面中央の向き）と平行になるように ADS Gun Rot を自動で合わせる。
	//   覗き穴（GetScopeReticleLocalOffset）を通る、この向きの直線が、筒の中心線。
	//   ゼロベクトル＝光軸を持たない（向きは合わせない）。既定はゼロ
	virtual Vector3 GetScopeOpticalAxisLocal() const { return Vector3(0.0f, 0.0f, 0.0f); }

	// スコープモデルを、装備中の武器から取得する(描画用)
	// ※スコープの見た目は武器ごとに異なるため、武器側が持つべき値
	virtual CStaticMeshRenderer& GetScopeMeshRenderer() = 0;

	// スコープモデルを、銃本体(GetGunOffsetPos/Rotで補正済みの銃)に対してどれだけ位置・回転補正するかを取得する
	// ※スコープの取り付け位置は銃のレール形状に依存するため、武器側が持つべき値
	virtual Vector3 GetScopeOffsetPos() const = 0;
	virtual Vector3 GetScopeOffsetRot() const = 0;

	// スコープの取り付け位置・回転補正を設定する
	// ※ E-6：調整パネルのビューポートギズモからの書き込み用。SetGunOffset* と同じくメンバ代入のみ
	virtual void SetScopeOffsetPos(const Vector3& pos) = 0;
	virtual void SetScopeOffsetRot(const Vector3& rot) = 0;

	// スコープモデルの縮尺補正値を取得・設定する（X/Y/Z 個別）
	// ※ 銃本体とは別素材(ダウンロードした汎用アセット)のため、銃と同じ縮尺補正が使えないことが多く、
	//   武器ごとに個別の値を持たせている。X/Y/Z を別々にできるのは、素材の縦横比が合わない時に潰すため。
	//   Set は E-6：ビューポートギズモの Scale ハンドルからの書き込み用（メンバ代入のみ、ini保存なし）
	virtual Vector3 GetScopeScale() const = 0;
	virtual void SetScopeScale(const Vector3& scale) = 0;

	// スコープのローカル空間内で、実際に覗き穴(レティクル)がある位置を取得する
	// ※ ADS時にPlayer側で「この点が画面中央に来るように」自動計算するための基準点。
	//   スコープモデルの原点(0,0,0)は取り付け根本にあることが多く、
	//   覗き穴そのものとは限らないため、武器ごとに個別に持たせている
	virtual Vector3 GetScopeReticleLocalOffset() const = 0;

	// 覗き穴(レティクル)のローカル位置を設定する
	// ※ E-6：ビューポートギズモの Reticle 対象（Move）から書き込む。黄色マーカーを
	//   スコープのガラス中心へ乗せてから「Align sight to center」を押す運用。メンバ代入のみ
	virtual void SetScopeReticleLocalOffset(const Vector3& offset) = 0;

	// ADS時のズーム倍率を取得する(1.0なら等倍＝見た目の変化なし)
	// ※スコープの種類によって倍率が異なるため、武器側が持つべき値
	virtual float GetAdsZoomMultiplier() const = 0;

	// この武器を持っている間の、移動速度の低下（%）。0 ＝ 低下なし、10 ＝ 10% 遅くなる
	// ※ 歩き・走り・しゃがみ歩きの全部に、同じ割合で効く。重い武器ほど、大きくする。
	//   移動時の揺れ（ヘッドボブ）は、実際に動いた速さに追従するので、遅くなれば、揺れも、小さく・ゆっくりになる
	virtual float GetMoveSpeedReductionPercent() const { return 0.0f; }

	// ADS（のぞき込み）中の、移動速度の低下（%）。ADS中は、この値だけを使う（上の腰撃ちの値には、重ねない）
	virtual float GetAdsMoveSpeedReductionPercent() const { return 0.0f; }

	// 動作確認用：この武器の調整パネルに出す値の表を返す（nullptr なら、パネルに何も出さない）。
	// ※ 武器ごとに調整したい値（グリップ・スコープ・反動など）は違うので、表の中身は武器側が作る。
	//   パネルの描画・ini の読み書きは、共通の WeaponTuningPanel が、この表を見て行う
	virtual WeaponTuningDesc* GetTuningDesc() { return nullptr; }

	// 発砲で後退中のスライドの、今フレームのローカルオフセット（銃メッシュのローカル単位）を取得する。
	// ※ Player 側でスコープをスライドに追従させる（腰撃ち時のみ）ために使う。
	//   スライドを持たない武器は 0 を返せばよい。
	virtual Vector3 GetSlideLocalOffset() const { return Vector3(0.0f, 0.0f, 0.0f); }

	// マズルフラッシュが今どれだけ光っているか（0=消えている、1=発砲直後の最大の明るさ）を取得する。
	// ※ 発砲からの経過時間で武器側が減衰させる。Player側はこの値を使って画面に描くか・
	//   どれくらいの大きさ/明るさで描くかを決めるだけ。既定値0＝フラッシュを描かない
	virtual float GetMuzzleFlashAlpha() const { return 0.0f; }

	// マズル（銃口）の位置を、銃メッシュのローカル空間（GetSlideLocalOffsetと同じ、生メッシュ座標）で取得する。
	// ※ Player側で、この点を銃のワールド行列で変換してフラッシュを描く位置を求める
	virtual Vector3 GetMuzzleLocalOffset() const { return Vector3(0.0f, 0.0f, 0.0f); }

	// マズル（銃口）のローカル位置を設定する
	// ※ E-6：ビューポートギズモ（Muzzle 対象、Move専用）からの書き込み用。
	//   SetScopeReticleLocalOffsetと同じくメンバ代入のみでweapon_tuning.iniへは保存しない
	virtual void SetMuzzleLocalOffset(const Vector3& offset) {}

	// マズルフラッシュ（画面に貼るテクスチャ）専用の位置を、銃メッシュのローカル空間で取得する。
	// ※ GetMuzzleLocalOffsetとは別の値。フラッシュ画像は中心が発光点と一致しないことがあるため、
	//   実弾の基準点（Muzzle）とは独立して見た目だけ調整できるようにしている
	virtual Vector3 GetMuzzleFlashLocalOffset() const { return Vector3(0.0f, 0.0f, 0.0f); }

	// マズルフラッシュ位置のローカル位置を設定する
	// ※ E-6：ビューポートギズモ（MuzzleFlash 対象、Move専用）からの書き込み用。メンバ代入のみ
	virtual void SetMuzzleFlashLocalOffset(const Vector3& offset) {}

	// ADS中の、マズルフラッシュ画像専用の位置（銃メッシュのローカル単位）を取得・設定する
	// ※ 腰撃ちでは銃が斜めに、ADSでは真っ直ぐに見えるため、1つの値では、両方で、銃口の先に合わせられない。
	//   そのため、腰撃ちとは別に持つ。ADS中は、こちらだけを使う。既定は、腰撃ちと同じ値（別の値を持たない武器は、今までと同じ）
	//   Set は、ギズモ（MuzzleFlash 対象・ADS中）からの書き込み用。メンバ代入のみ（保存は、行の右クリックか Save all）
	virtual Vector3 GetMuzzleFlashLocalOffsetAds() const { return GetMuzzleFlashLocalOffset(); }
	virtual void SetMuzzleFlashLocalOffsetAds(const Vector3& offset) {}

	// マズルフラッシュ画像の最大サイズ（ワールド単位、発砲直後の大きさ）を取得する
	// ※ 銃口の大きさ・好みは武器ごとに違うため武器側が持つ。Player側はこの値と
	//   GetMuzzleFlashAlpha()（減衰）から実際の大きさを決めて描くだけ
	virtual float GetMuzzleFlashSize() const { return 0.3f; }

	// ADS中の、マズルフラッシュ画像の最大サイズ（ワールド単位、発砲直後の大きさ）を取得する
	// ※ ADS中は、ズームや、銃がカメラに近づくことで、フラッシュが大きく見えすぎるため、腰撃ちとは別の値を持てるようにしている。
	//   既定は、腰撃ちと同じ値（別の値を持たない武器は、今までと同じ見た目になる）
	virtual float GetMuzzleFlashSizeAds() const { return GetMuzzleFlashSize(); }

	// この武器の反動・拡散の個性（連射パターン・キック量・拡散量）を取得する
	// ※武器ごとに反動パターンや腰撃ち精度が異なるため、武器側が持つべき値。
	//   全武器共通の回復速度などはPlayer側の定数に残している
	virtual const WeaponRecoilProfile& GetRecoilProfile() const = 0;

	// この武器の、移動時の揺れ（ヘッドボブ）の個性を取得する
	// ※ 揺れの大きさ・速さは、武器の重さや取り回しで変えたいので、武器側が持つ
	virtual const WeaponBobProfile& GetBobProfile() const = 0;

	// 1フレーム毎、連射間隔・リロードのクールダウンを進める
	virtual void Update(uint64_t delta) = 0;

	// ※ origin … 実弾の当たり判定・移動の基準点（視点位置）
	//   muzzleWorldPos … トレーサー（弾道の見た目）だけの始点。銃口の見た目の位置なので、
	//                    originとは別に渡す（実弾はorigin基準のまま、見た目だけ銃口から出す）
	//   trackedCamera … ADS時のみ非nullptr。非nullptrならトレーサーは毎フレームこのカメラの
	//                    現在の向きを使って描く（Bullet::Setupへそのまま渡す）
	virtual bool TryFire(const Vector3& origin, const Vector3& muzzleWorldPos, const Vector3& direction, IObjectSpawner* spawner, bool press, bool trigger, const FPSCamera* trackedCamera) = 0;

	virtual void Reload() = 0;

	// リロードの速さの倍率を設定する（1.0 ＝ 通常、1.3 ＝ 30%速い＝リロード時間が 1÷1.3）。撃破ボーナスで、Player が毎フレーム渡す
	// ※ 倍率は、Reload() で、リロードを始める時に決まる（リロードの途中で変えても、その回の長さは変わらない）。
	//   武器が、弾切れの時に自分から Reload() を呼ぶことがあるので、Reload() の引数ではなく、武器が倍率を持つ形にしている
	virtual void SetReloadSpeedScale(float scale) { (void)scale; }

	virtual int  GetCurrentAmmo() const = 0;
	virtual int  GetMagazineCapacity() const = 0;
	virtual bool IsReloading() const = 0;

	// 今のリロードに掛かる時間（秒）。Reload() で始まったリロードの、全体の長さ。
	// ※ 腕のリロードアニメーションを、この時間にぴったり合わせて再生するために使う（リロード開始の直後に取得する）
	virtual float GetReloadDuration() const = 0;

	// HUD に出す武器名（英語の大文字。例："PISTOL"）。調整パネル用の名前（WeaponTuningDesc::name）とは別
	virtual const char* GetDisplayName() const = 0;

	// 取り出し（装備した直後に、腕・銃を持ち上げる動き）に掛かる時間（秒）。武器ごとに決める
	virtual float GetDrawDuration() const = 0;

	// 持ち替えで外す時に呼ぶ。リロード・連射間隔・マズルフラッシュを止める。弾数は変えない
	// ※ 外した武器は Update が呼ばれず時間が止まるので、リロードの途中のまま残らないようにするため
	virtual void CancelActions() = 0;

	// リロードなどを止めて、弾を満タンにする（チャレンジを始める時）
	virtual void RefillAmmo() = 0;
};