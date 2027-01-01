#pragma once
#include <QVariantAnimation>
#include <functional>

// 画面の動きをまとめます。動きの種類ごとに緩急を変え、等速の動きは見せません。
enum class Ease
{
	Enter,  // 速く始まり、静かに止まる。現れるとき
	Leave,  // ゆっくり始まり、すっと消える。場所を空けるとき
	Reveal, // ためてから一気に広がる。画面全体が変わるとき
	Glide,  // 静かに出て、静かに着く。別の場所へ移るとき
	Pop,    // 行き過ぎてから戻る。受け取ったとき
	Clock   // 等速。部分ごとに緩急を付けるための時計で、見える動きには使わない
};
// 時間が0から1まで進む間の位置。0から始まり1で終わります。
double eased(Ease ease, double progress);
// 時計で動かす部分1つ分。delayミリ秒待ち、lengthミリ秒かけて動きます。
inline double stage(double ms, double delay, double length, Ease ease) { return eased(ease, (ms - delay) / length); }
inline double mix(double from, double to, double part) { return from + (to - from) * part; }
// 揺れながら止まる動き。1から始まり、periodミリ秒ごとに往復し、restミリ秒で0に落ち着きます。
double swing(double ms, double period, double rest);

// Windowsの「アニメーション効果」がオフなら、動かさずに結果だけを見せます。
bool animated();

// 数値1つの動き。動いている間だけchangedを呼び、止まると何もしません。
class Motion final : public QVariantAnimation
{
public:
	Motion(QObject* parent, double start, std::function<void()> changed);
	void go(double target, int ms, Ease ease, std::function<void()> done = {});
	// 0からmsまで進む時計として使います。
	void run(int ms, std::function<void()> done = {});
	// 動かさずに、すぐ値を変えます。
	void set(double value);
	double now() const { return at; }

protected:
	void updateCurrentValue(const QVariant& value) override;

private:
	double at;
	std::function<void()> changed, done;
};
