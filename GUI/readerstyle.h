#pragma once
#include "controls.h"
#include <QPlainTextEdit>
#include <QTextCursor>

class ReaderComboBox final : public Choice
{
public:
	explicit ReaderComboBox(QWidget* parent = nullptr);
	// 閉じているときに、項目の文字の代わりに表示する短い名前
	static constexpr int ShortText = Qt::UserRole + 2;
	// 一覧の行の先頭に付ける印。色だけに頼らないよう、種類の名前も行に書きます。
	static constexpr int Mark = Qt::UserRole + 3;
	enum MarkKind { Other, Suggested, Body, Name };
	// 項目が1つ以下の間は、枠も矢印もない名前の表示欄にします。複数になると選べる一覧に変わります。
	void showNameOnly(const QString& emptyText);
	// 一覧に印を描きます。
	void showMarks();
protected:
	void paintEvent(QPaintEvent* event) override;
private:
	void updateMode();
	bool nameOnly = false;
	QString emptyText;
	Motion connected; // ゲームに接続した印
};

// 本文欄。文章がない間は、読み物の画面のように案内文を1文字ずつ出します。
// 新しい文が届くと左端のしおりが移り、文字が頭から順に現れます。動くのはこの欄の中だけです。
class ReaderText final : public QPlainTextEdit
{
public:
	explicit ReaderText(QWidget* parent = nullptr);
	void setHint(const QString& text);
	// 末尾のcharacters文字が、いま届いた文です。
	void arrived(int characters);
	// 履歴を丸ごと入れ替えたときは、しおりを最後の文に置きます。
	void settle();
protected:
	void changeEvent(QEvent* event) override;
	void showEvent(QShowEvent* event) override;
	void paintEvent(QPaintEvent* event) override;
private:
	struct Passage { int first = -1, last = -1; }; // 文の最初と最後の段落
	void typeHint();
	void paintHint(QPainter& painter);
	void paintRibbon(QPainter& painter);
	void revealLetters();
	void dressLetters(double part);
	void finishLetters();
	QRect ribbonArea() const;
	QString hint;
	QRect hintArea; // 案内文を描いた範囲。動きの間はここだけを描き直します。
	Passage before, now;
	QTextCursor fresh; // 文字を現している途中の範囲
	qint64 lastArrival = 0;
	Motion typing, travel, letters;
};

// ウィンドウの縦横比に合わせて背景を描きます。
class ReaderSurface final : public QWidget
{
public:
	using QWidget::QWidget;
	// 左右の端をそろえ、操作列の高さを統一します。配色を設定した後に呼びます。
	void alignControls();
	void resizeEvent(QResizeEvent* event) override;
	QSize minimumSizeHint() const override;

protected:
	void paintEvent(QPaintEvent* event) override;

private:
	int labelWidth = 0; // 「ゲーム」と「抽出元」の見出しに共通の幅
	int extraWidth = 0; // ロゴを表示している間だけ見出しに足す幅
};
