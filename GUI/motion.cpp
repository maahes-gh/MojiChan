#include "motion.h"
#include <QCoreApplication>
#include <QEasingCurve>
#include <array>
#include <cmath>
#include <qt_windows.h>

namespace
{
	QEasingCurve make(Ease ease)
	{
		QEasingCurve curve(QEasingCurve::BezierSpline);
		const auto bezier = [&](double x1, double y1, double x2, double y2) {
			curve.addCubicBezierSegment({ x1, y1 }, { x2, y2 }, { 1, 1 });
		};
		switch (ease)
		{
		case Ease::Enter: bezier(0, .31, .18, .99); break;
		case Ease::Leave: bezier(.64, .08, 1, .97); break;
		case Ease::Reveal: bezier(.87, .05, .02, .97); break;
		case Ease::Glide: bezier(.78, .01, .19, .98); break;
		case Ease::Pop:
			curve.addCubicBezierSegment({ .12, .5 }, { .24, 1.2 }, { .4, 1.2 });
			curve.addCubicBezierSegment({ .52, 1.2 }, { .58, .94 }, { .7, .94 });
			curve.addCubicBezierSegment({ .8, .94 }, { .88, 1 }, { 1, 1 });
			break;
		case Ease::Clock: return QEasingCurve::Linear;
		}
		return curve;
	}
}

double eased(Ease ease, double progress)
{
	// 曲線の計算は重いので、最初の1回だけ512段の表を作り、その間を直線で補います。
	static constexpr int steps = 512;
	static const auto tables = [] {
		std::array<std::array<double, steps + 2>, size_t(Ease::Clock) + 1> all;
		for (size_t i = 0; i < all.size(); ++i)
		{
			const auto curve = make(Ease(i));
			for (int step = 0; step < steps; ++step) all[i][step] = curve.valueForProgress(double(step) / steps);
			all[i][steps] = all[i][steps + 1] = 1;
		}
		return all;
	}();
	const double at = qBound(0., progress, 1.) * steps;
	const auto before = size_t(at);
	const auto& table = tables[size_t(ease)];
	return mix(table[before], table[before + 1], at - double(before));
}

double swing(double ms, double period, double rest)
{
	if (ms < 0 || ms >= rest) return 0;
	const double left = 1 - ms / rest;
	return std::cos(2 * 3.14159265358979 * ms / period) * left * left;
}

bool animated()
{
	if (qApp->property("still").toBool()) return false; // 画像を比べるテスト用
	BOOL on = TRUE;
	SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &on, 0);
	return on;
}

Motion::Motion(QObject* parent, double start, std::function<void()> changed) :
	QVariantAnimation(parent), at(start), changed(std::move(changed))
{
	connect(this, &QVariantAnimation::finished, this, [this] {
		if (const auto last = std::exchange(done, {})) last();
	});
}

void Motion::go(double target, int ms, Ease ease, std::function<void()> whenDone)
{
	if (ms <= 0 || !animated())
	{
		set(target);
		if (whenDone) whenDone();
		return;
	}
	stop();
	done = std::move(whenDone);
	setStartValue(at);
	setEndValue(target);
	setEasingCurve(make(ease));
	setDuration(ms);
	start();
}

void Motion::run(int ms, std::function<void()> whenDone)
{
	at = 0;
	go(ms, ms, Ease::Clock, std::move(whenDone));
}

void Motion::set(double value)
{
	stop();
	done = {};
	at = value;
	changed();
}

void Motion::updateCurrentValue(const QVariant& value)
{
	if (state() == Stopped) return; // 準備の間にQtが知らせる開始時の値は使いません。
	// 曲線の計算には誤差があるので、最後は必ず目標の値にします。
	at = currentTime() >= duration() ? endValue().toDouble() : value.toDouble();
	changed();
}
