#pragma once
#include "motion.h"
#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QListView>
#include <QPushButton>
#include <QSpinBox>

// 押すもの、選ぶものの部品です。標準の操作と読み上げはQtのまま使い、見た目の応答だけを足します。

// カーソルの入った点から光が広がり、押した点から輪が広がるボタン
class Button : public QPushButton
{
public:
	explicit Button(QWidget* parent = nullptr) : Button({}, parent) {}
	explicit Button(const QString& text, QWidget* parent = nullptr);
	// 使えるようになったことを、光の帯で1度だけ知らせます。
	void shine();
	// 金色で塗り、次に押すボタンとして見せます。
	void setPrimary(bool primary);

protected:
	void enterEvent(QEvent* event) override;
	void leaveEvent(QEvent* event) override;
	void mousePressEvent(QMouseEvent* event) override;
	void paintEvent(QPaintEvent* event) override;

private:
	QPointF entered, touched;
	Motion spread, glow, ring, gleam;
};

// 中央から色が育ち、そのあとに線が描かれるチェック欄
class Check : public QCheckBox
{
public:
	explicit Check(QWidget* parent = nullptr) : Check({}, parent) {}
	explicit Check(const QString& text, QWidget* parent = nullptr);
	QSize sizeHint() const override;
	QSize minimumSizeHint() const override { return sizeHint(); }

protected:
	void paintEvent(QPaintEvent* event) override;
	void enterEvent(QEvent* event) override { update(); QCheckBox::enterEvent(event); }
	void leaveEvent(QEvent* event) override { update(); QCheckBox::leaveEvent(event); }
	bool hitButton(const QPoint& point) const override { return rect().contains(point); }

private:
	Motion tick;
};

// 開くと矢印が反転する選択欄
class Choice : public QComboBox
{
public:
	explicit Choice(QWidget* parent = nullptr);
	void showPopup() override;
	void hidePopup() override;

protected:
	void paintEvent(QPaintEvent* event) override;
	void paintArrow(QPainter& painter);
	// 設定画面をスクロールするつもりの操作で、値が変わらないようにします。
	void wheelEvent(QWheelEvent* event) override;

private:
	Motion open;
};

// 上下の矢印を、ほかの部品と同じ線で描く数値欄
class Number final : public QSpinBox
{
public:
	using QSpinBox::QSpinBox;

protected:
	void paintEvent(QPaintEvent* event) override;
	void wheelEvent(QWheelEvent* event) override;
};

// 横に並んだ見出し。選んだ印が、進む側の端から先に伸びて移ります。
class Segments final : public QWidget
{
public:
	explicit Segments(QWidget* parent = nullptr);
	void add(const QString& name);
	std::function<void(int index, bool forward)> changed;

protected:
	void paintEvent(QPaintEvent* event) override;
	void resizeEvent(QResizeEvent* event) override;

private:
	void follow(bool slowly);
	QList<QAbstractButton*> all;
	int last = 0;
	Motion left, right;
};

// 選んだ行の帯が、前の行から移動する一覧
class GameList final : public QListView
{
public:
	explicit GameList(QWidget* parent = nullptr);

protected:
	void paintEvent(QPaintEvent* event) override;
	void currentChanged(const QModelIndex& now, const QModelIndex& before) override;

private:
	QPersistentModelIndex from; // 帯が出発した行
	Motion travel;
};

// 題字。起動時に1文字ずつ上がり、最後に金の点が弾みます。触れると左から順に跳ねます。
class Wordmark final : public QWidget
{
public:
	explicit Wordmark(QWidget* parent = nullptr);
	QSize sizeHint() const override;
	QSize minimumSizeHint() const override { return sizeHint(); }
	void play();

protected:
	void paintEvent(QPaintEvent* event) override;
	void enterEvent(QEvent* event) override;

private:
	Motion rise, hop;
};

// 画面の下に出す短い知らせ。印を描いてから文字を見せます。
class Notice final : public QLabel
{
public:
	enum Kind { Plain, Done, Alarm };
	explicit Notice(QWidget* parent = nullptr);
	void say(const QString& text, Kind kind = Plain);

protected:
	void paintEvent(QPaintEvent* event) override;

private:
	Kind kind = Plain;
	Motion clock;
};

void drawTick(QPainter& painter, const QPolygonF& points, double part, const QColor& color, double width = 2);

// 変わる前の画面を上に重ね、変わった後の画面を見せていきます。
namespace Scene
{
	// pointを中心に円を広げます。pointは画面全体での位置です。
	void reveal(const QList<QWidget*>& windows, QPoint point, const std::function<void()>& change);
	// 左右に少しずらしながら入れ替えます。
	void slide(QWidget* page, bool forward, const std::function<void()>& change);
	// メニューと小さな画面を、開くときに浮かび上がらせます。題名の帯の明暗もそろえます。
	void install();
	void paintTitleBar(QWidget* window);
}
