#include "readerstyle.h"
#include "reader.h"
#include <QApplication>
#include <QPainter>
#include <QProxyStyle>
#include <QAbstractItemView>
#include <QEvent>
#include <QStyleOption>
#include <QStylePainter>

namespace
{
	// 標準の操作やキーボード入力を保ち、チェックと矢印だけを描き分けます。
	class ReaderStyle final : public QProxyStyle
	{
	public:
		ReaderStyle() : QProxyStyle("Fusion") {}

		void drawPrimitive(PrimitiveElement element, const QStyleOption* opt,
			QPainter* painter, const QWidget* widget) const override
		{
			if (element != PE_IndicatorCheckBox)
				return QProxyStyle::drawPrimitive(element, opt, painter, widget);

			painter->save();
			painter->setRenderHint(QPainter::Antialiasing);
			if (!(opt->state & State_Enabled)) painter->setOpacity(.5);
			const QPointF center = QRectF(opt->rect).center();
			painter->translate(center);
			const bool checked = opt->state & State_On;
			const bool active = opt->state & (State_HasFocus | State_MouseOver);
			const auto gold = opt->palette.highlight().color();
			const qreal side = qMin(opt->rect.width(), opt->rect.height()) - 1;
			painter->setPen(checked || active ? gold : opt->palette.mid().color());
			painter->setBrush(checked ? gold : Qt::transparent);
			painter->drawRoundedRect(QRectF(-side/2, -side/2, side, side), 3, 3);
			if (checked)
			{
				painter->setPen(QPen(opt->palette.highlightedText().color(), 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
				painter->drawPolyline(QPolygonF() << QPointF(-3.5, 0) << QPointF(-1, 2.5) << QPointF(3.5, -2.5));
			}
			painter->restore();
		}
	};
}

void StyleCheckBoxes(QWidget* window)
{
	auto style = new ReaderStyle;
	style->setParent(window);
	for (auto* box : window->findChildren<QCheckBox*>()) box->setStyle(style);
}

void ReaderSurface::alignControls()
{
	// 太字や余白の指定が反映された後の大きさを測ります。
	for (auto* control : findChildren<QWidget*>()) control->ensurePolished();
	auto* source = findChild<QLabel*>("sourceLabel");
	labelWidth = qMax(findChild<QLabel*>("gameLabel")->sizeHint().width(), source->sizeHint().width());
	int height = 0;
	const auto controls = findChildren<QPushButton*>();
	const auto lists = findChildren<QComboBox*>();
	for (auto* button : controls) height = qMax(height, button->sizeHint().height());
	for (auto* list : lists) height = qMax(height, list->sizeHint().height());
	for (auto* button : controls) button->setFixedHeight(height);
	for (auto* list : lists) list->setFixedHeight(height);
	// 上の段を「接続と切断」「詳細と設定」の2組に分け、下の段の部品を各組の幅に合わせます。
	auto pair = [this](const char* left, const char* right) {
		return findChild<QPushButton*>(left)->sizeHint().width() + 10 + findChild<QPushButton*>(right)->sizeHint().width();
	};
	auto* showAll = findChild<QPushButton*>("showAllButton");
	findChild<QPushButton*>("recommendButton")->setFixedWidth(pair("attachButton", "detachButton"));
	showAll->setFixedWidth(pair("advancedButton", "settingsButton"));
	findChild<QPushButton*>("saveButton")->setFixedWidth(showAll->width());
}

void ReaderSurface::resizeEvent(QResizeEvent* event)
{
	QWidget::resizeEvent(event);
	// 狭い画面ではロゴを短い見出しに替えます。どちらでも2つの一覧の左端をそろえます。
	auto* mark = findChild<QLabel*>("wordmark");
	auto* game = findChild<QLabel*>("gameLabel");
	auto* source = findChild<QLabel*>("sourceLabel");
	if (!mark || !game || !source) return;
	const bool wide = width() >= 760;
	mark->setVisible(wide);
	game->setVisible(!wide);
	const int wideLabel = qMax(labelWidth, mark->sizeHint().width());
	extraWidth = wide ? wideLabel - labelWidth : 0;
	game->setFixedWidth(labelWidth);
	mark->setFixedWidth(wideLabel);
	source->setFixedWidth(labelWidth + extraWidth);
	// 抽出元の一覧は本文の右端まで広げ、届いた文を読んで選べるようにします。
	auto* sources = findChild<QComboBox*>("ttCombo");
	sources->view()->setMinimumWidth(width() - 22 - 10 - 22 - source->width());
}

QSize ReaderSurface::minimumSizeHint() const
{
	// ロゴの幅を最小サイズに含めると、ロゴを隠せる幅まで縮められなくなります。
	const auto size = QWidget::minimumSizeHint();
	return { size.width() - extraWidth, size.height() };
}

void ReaderComboBox::showNameOnly(const QString& text)
{
	nameOnly = true;
	emptyText = text;
	connect(model(), &QAbstractItemModel::rowsInserted, this, [this] { updateMode(); });
	connect(model(), &QAbstractItemModel::rowsRemoved, this, [this] { updateMode(); });
	updateMode();
}

void ReaderComboBox::updateMode()
{
	const bool choice = count() > 1;
	if (!choice) hidePopup();
	// 選ぶものがない間は押せず、キーボードの移動先にもなりません。
	setEnabled(choice);
	update();
}

void ReaderComboBox::paintEvent(QPaintEvent*)
{
	if (nameOnly && count() < 2)
	{
		QPainter painter(this);
		const auto text = count() ? currentText() : emptyText;
		painter.setPen(palette().color(QPalette::Active, count() ? QPalette::Text : QPalette::PlaceholderText));
		painter.drawText(rect().adjusted(13, 0, -6, 0), Qt::AlignVCenter | Qt::AlignLeft,
			fontMetrics().elidedText(text, Qt::ElideRight, width() - 19));
		return;
	}
	QStylePainter painter(this);
	QStyleOptionComboBox option;
	initStyleOption(&option);
	const auto brief = currentData(ShortText).toString();
	if (!brief.isEmpty()) option.currentText = brief;
	painter.setPen(palette().color(QPalette::Text));
	painter.drawComplexControl(QStyle::CC_ComboBox, option);
	painter.drawControl(QStyle::CE_ComboBoxLabel, option);
	painter.setRenderHint(QPainter::Antialiasing);
	painter.translate(width() - 16, height() / 2);
	painter.setPen(QPen(hasFocus() ? palette().highlight().color() : palette().placeholderText().color(),
		1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	painter.drawPolyline(QPolygonF() << QPointF(-4, -2) << QPointF(0, 2) << QPointF(4, -2));
}

void ReaderText::changeEvent(QEvent* event)
{
	QPlainTextEdit::changeEvent(event);
	// 案内文は内側の描画領域の文字サイズで表示されます。配色を設定すると本文欄から引き継がれなくなるため、ここで合わせます。
	if (event->type() == QEvent::FontChange) viewport()->setFont(font());
}

void ReaderSurface::paintEvent(QPaintEvent*)
{
	QPainter painter(this);
	const bool dark = palette().window().color().lightness() < 128;
	painter.fillRect(rect(), palette().window());
	// 画面に対する相対座標を使い、背景画像や外部のフォントに依存しません。
	painter.scale(width(), height());
	auto glow = [&](qreal x, qreal y, qreal radius, const QColor& tint) {
		QRadialGradient gradient(x, y, radius);
		gradient.setColorAt(0, tint);
		gradient.setColorAt(1, Qt::transparent);
		painter.fillRect(QRectF(0, 0, 1, 1), gradient);
	};
	glow(.08, .04, .62, dark ? "#1a2035" : "#e2e7f6");
	glow(.94, .18, .48, dark ? "#151725" : "#edf0f7");
	glow(.19, .98, .38, dark ? "#101423" : "#edf0f7");
	glow(.81, .96, .48, dark ? "#2a2115" : "#fbecd0");
}

void Reader::applyTheme(bool dark)
{
	const QColor base(dark ? "#0c0c10" : "#ffffff");
	const QColor surface(dark ? "#151517" : "#f7f7f8");
	const QColor ink(dark ? "#f4f2ee" : "#171717");
	const QColor gold(dark ? "#d4b483" : "#806133");
	const QColor onGold(dark ? "#19140e" : "#ffffff");
	const QColor muted(dark ? "#a1a1aa" : "#66666d");
	QPalette palette;
	for (auto role : { QPalette::WindowText, QPalette::Text, QPalette::ButtonText, QPalette::ToolTipText })
	{
		palette.setColor(role, ink);
		palette.setColor(QPalette::Disabled, role, muted);
	}
	palette.setColor(QPalette::Window, base);
	palette.setColor(QPalette::Base, surface);
	palette.setColor(QPalette::AlternateBase, base);
	palette.setColor(QPalette::Button, surface);
	palette.setColor(QPalette::Mid, dark ? "#8d8d95" : "#77777e");
	palette.setColor(QPalette::ToolTipBase, surface);
	palette.setColor(QPalette::PlaceholderText, muted);
	palette.setColor(QPalette::Highlight, gold);
	palette.setColor(QPalette::HighlightedText, onGold);
	const QFont reading = textOutput->font();
	QApplication::setPalette(palette);

	QFont title("Segoe UI", 18, QFont::Bold);
	title.setLetterSpacing(QFont::AbsoluteSpacing, -0.8);
	wordmark->setFont(title);
	wordmark->setText(QString("MojiChan<span style='color:%1'>.</span>").arg(gold.name()));
	wordmark->setIndent(0);
	wordmark->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
	// 接続や設定の画面にも同じボタンと入力欄を使います。
	qApp->setStyleSheet(QString(R"(
		QLabel#wordmark { padding-right: 6px; }
		QLabel#gameLabel, QLabel#sourceLabel { color: %4; font-weight: bold; }
		QLabel#statusLabel { color: %5; }
		QPushButton, #centralWidget QComboBox, QPlainTextEdit, QDialog QLineEdit, QDialog QListView {
			background: %1; color: %2; border: 1px solid %3; border-radius: 6px;
		}
		QPlainTextEdit { border-radius: 10px; selection-background-color: %4; selection-color: %6; }
		QPushButton { padding: 7px 14px; }
		QDialog QLineEdit { padding: 6px 10px; }
		QDialog QListView { padding: 6px; outline: none; }
		QDialog QListView::item { border-radius: 6px; }
		QDialog QListView::item:hover { background: %8; }
		QLabel#emptyList { color: %5; }
		QDialog QListView::item:selected { background: %4; color: %6; }
		QDialog QPushButton { min-width: 64px; }
		#centralWidget QComboBox { padding: 7px 26px 7px 12px; }
		#centralWidget QComboBox::drop-down { width: 26px; border: none; }
		#centralWidget QComboBox::down-arrow { image: none; }
		#centralWidget QComboBox QAbstractItemView { background: %7; color: %2; selection-background-color: %4; selection-color: %6; }
		#centralWidget QComboBox QAbstractItemView::item { min-height: 28px; padding: 0 6px; }
		QPushButton:disabled, #centralWidget QComboBox:disabled { color: %5; background: transparent; }
		QPushButton:enabled:hover, #centralWidget QComboBox:enabled:hover { border-color: %4; background: %8; }
		QPushButton:pressed { background: %7; }
		QPushButton:checked, QPushButton:checked:hover { color: %4; border-color: %4; background: %10; }
		QPushButton::menu-indicator { subcontrol-origin: padding; subcontrol-position: right center; right: 9px; }
		QPushButton#attachButton { font-weight: bold; }
		QPushButton#attachButton[primary="true"], QDialog QPushButton:default:enabled { background: %4; color: %6; border-color: %4; font-weight: bold; }
		QPushButton#attachButton[primary="true"]:hover, QDialog QPushButton:default:enabled:hover { background: %9; }
		QPushButton:focus, #centralWidget QComboBox:focus, QPlainTextEdit:focus, QDialog QLineEdit:focus, QDialog QListView:focus { border-color: %4; }
		QPushButton#attachButton[primary="true"]:focus, QDialog QPushButton:default:focus { border: 2px solid %2; padding: 6px 12px; }
		QCheckBox { spacing: 7px; margin-left: 5px; }
		QCheckBox::indicator { width: 16px; height: 16px; }
		QCheckBox:hover, QCheckBox:focus { color: %4; }
	)").arg(dark ? "rgba(255,255,255,9)" : "rgba(0,0,22,7)", ink.name(),
		dark ? "rgba(255,255,255,36)" : "rgba(0,0,32,34)", gold.name(), muted.name(),
		onGold.name(), surface.name(), dark ? "rgba(255,255,255,18)" : "rgba(67,42,5,20)",
		gold.darker(106).name()).arg(dark ? "rgba(212,180,131,44)" : "rgba(128,97,51,34)"));
	// 配色を設定し直すと、本文と案内文の文字が起動時のものに戻るため、変更前の文字を設定し直します。
	textOutput->setFont(reading);
	textOutput->viewport()->setFont(reading);
	centralWidget->update();
}
