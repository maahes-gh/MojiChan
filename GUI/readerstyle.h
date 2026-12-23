#pragma once
#include <QWidget>
#include <QComboBox>
#include <QPlainTextEdit>

class ReaderComboBox final : public QComboBox
{
public:
	using QComboBox::QComboBox;
	// 閉じているときに、項目の文字の代わりに表示する短い名前
	static constexpr int ShortText = Qt::UserRole + 2;
	// 項目が1つ以下の間は、枠も矢印もない名前の表示欄にします。複数になると選べる一覧に変わります。
	void showNameOnly(const QString& emptyText);
protected:
	void paintEvent(QPaintEvent* event) override;
private:
	void updateMode();
	bool nameOnly = false;
	QString emptyText;
};

// 本文欄。文章がない間の案内文も、本文と同じ文字サイズで表示します。
class ReaderText final : public QPlainTextEdit
{
public:
	using QPlainTextEdit::QPlainTextEdit;
protected:
	void changeEvent(QEvent* event) override;
};

// 画面内のチェック欄を、明暗どちらの背景でも見える枠で描きます。
void StyleCheckBoxes(QWidget* window);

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
