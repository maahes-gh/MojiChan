#pragma once
#include <QColor>

class QPainter;
class QWidget;

// 画面の配色。金を主役にし、その補色(青)の両隣にある藤色と水色を補助に使います。
struct Theme
{
	bool dark;
	QColor base, surface;      // 背景と、その上に重なる面
	QColor ink, second, muted; // 文字。大切なものほど濃い
	QColor chosen;             // 選んでいるもの。彩度を落とした青
	QColor gold, bright, sign; // 次に押すボタン、その上にカーソルがあるとき、金色の文字と印
	QColor line, fill, hover;  // 枠、ボタンの地、触れたときの光
	QColor violet, sky;        // 藤色と水色
	QColor alarm;
};

const Theme& theme();
// アプリ全体の配色を切り替えます。
void setTheme(bool dark);
QColor faded(QColor color, double part);

// 四隅に淡い光を置いた背景。画面を描き直すたびに計算しないよう、大きさごとに1枚だけ残します。
void paintBackdrop(QPainter& painter, const QWidget* surface);
