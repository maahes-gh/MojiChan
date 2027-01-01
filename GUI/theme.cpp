#include "theme.h"
#include <QApplication>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QWidget>

namespace
{
	// 色相は、明るさの感じ方がそろうOKLCHの角度で決めています。金は80°、藤色は290°、水色は230°です。
	// 藤色と水色は、金の補色(260°)から両側へ30°ずつ離した「分裂補色」です。面積の広い色ほど彩度を下げます。
	const Theme light{ false,
		"#ffffff", "#ffffff",
		"#171717", "#4b4b53", "#585860",
		"#dde1ec",
		"#e0b466", "#eac686", "#715215",
		QColor(0, 0, 32, 44), QColor(0, 0, 22, 9), QColor(0, 0, 22, 20),
		"#543f9c", "#0b79a0",
		"#a72a20" };
	const Theme dark{ true,
		"#0c0c10", "#1b1b21",
		"#f4f2ee", "#b7b6bb", "#a2a2ab",
		"#34384a",
		"#d4b483", "#dfc59c", "#d9bd90",
		QColor(255, 255, 255, 40), QColor(255, 255, 255, 12), QColor(255, 255, 255, 26),
		"#8674d6", "#55c3f2",
		"#f0a196" };
	const Theme* current = &dark;

	const char* const styleSheet = R"(
		QPushButton, QComboBox, QLineEdit, QSpinBox, QListView, QPlainTextEdit {
			background: @fill; color: @ink; border: 1px solid @line; border-radius: 6px;
			selection-background-color: @chosen; selection-color: @ink;
		}
		QPlainTextEdit { border-radius: 10px; }
		QPushButton { padding: 7px 14px; }
		QPushButton:enabled:hover, QComboBox:enabled:hover { border-color: @muted; }
		QPushButton:disabled, QComboBox:disabled, QSpinBox:disabled { color: @muted; background: transparent; }
		QPushButton:checked { background: @chosen; border-color: @violet; }
		QPushButton:focus, QComboBox:focus, QLineEdit:focus, QSpinBox:focus, QListView:focus { border-color: @ink; }
		QPlainTextEdit:focus { border-color: @muted; }
		QPushButton::menu-indicator { subcontrol-origin: padding; subcontrol-position: right center; right: 9px; }
		QPushButton#attachButton { font-weight: bold; }
		QPushButton[primary="true"]:enabled, QDialog QPushButton:default:enabled {
			background: @gold; color: #19140e; border-color: @gold; font-weight: bold;
		}
		QPushButton[primary="true"]:enabled:hover, QDialog QPushButton:default:enabled:hover { background: @bright; border-color: @bright; }
		QPushButton[primary="true"]:enabled:focus, QDialog QPushButton:default:enabled:focus { border: 2px solid @ink; padding: 6px 13px; }
		QPushButton#updateButton { background: @chosen; border-color: @violet; font-weight: bold; }
		QPushButton#updateButton:hover, QPushButton#updateButton:focus { border-color: @ink; }
		QDialog QPushButton { min-width: 64px; }
		QLineEdit { padding: 6px 10px; }
		QSpinBox { padding: 5px 24px 5px 8px; min-width: 94px; }
		QSpinBox::up-button, QSpinBox::down-button { subcontrol-origin: border; width: 24px; border: none; background: transparent; }
		QSpinBox::up-button { subcontrol-position: top right; margin-top: 3px; }
		QSpinBox::down-button { subcontrol-position: bottom right; margin-bottom: 3px; }
		QSpinBox::up-button:hover, QSpinBox::down-button:hover { background: @fill; }
		QSpinBox::up-arrow, QSpinBox::down-arrow { image: none; }
		QComboBox { padding: 7px 26px 7px 12px; }
		QDialog QComboBox { padding: 5px 26px 5px 10px; }
		QComboBox::drop-down { width: 26px; border: none; }
		QComboBox::down-arrow { image: none; }
		QComboBox QAbstractItemView { background: @surface; border: 1px solid @line; border-radius: 0; padding: 0; outline: none; }
		QComboBox QAbstractItemView::item { min-height: 28px; padding: 0 6px; }
		QDialog QListView { padding: 6px; outline: none; }
		QDialog QListView::item:selected, QDialog QListView::item:hover { background: transparent; color: @ink; }
		QLabel#gameLabel, QLabel#sourceLabel { color: @second; font-weight: bold; }
		QLabel#statusLabel, QLabel#detail, QLabel#emptyList { color: @second; }
		QLabel#updateState { font-weight: bold; }
		QRadioButton { background: transparent; color: @second; border: 2px solid transparent; border-radius: 6px; padding: 6px 18px; spacing: 0; }
		QRadioButton::indicator { width: 0; height: 0; }
		QRadioButton:hover, QRadioButton:checked { color: @ink; }
		QRadioButton:focus { border-color: @ink; }
		QMenu { background: @surface; color: @ink; border: 1px solid @line; padding: 5px; }
		QMenu::item { padding: 6px 26px 6px 14px; border-radius: 4px; }
		QMenu::item:selected { background: @chosen; }
		QMenu::item:disabled { color: @muted; }
		QMenu::separator { height: 1px; background: @line; margin: 5px 8px; }
		QToolTip { background: @surface; color: @ink; border: 1px solid @line; padding: 4px; }
		QScrollBar:vertical { background: transparent; width: 9px; margin: 3px 2px 3px 0; }
		QScrollBar::handle:vertical { background: @scroll; border-radius: 3px; min-height: 30px; }
		QScrollBar::handle:vertical:hover { background: @muted; }
		QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
		QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
	)";
}

const Theme& theme() { return *current; }

QColor faded(QColor color, double part)
{
	color.setAlphaF(color.alphaF() * qBound(0., part, 1.));
	return color;
}

void setTheme(bool on)
{
	current = on ? &dark : &light;
	const auto& t = *current;
	QPalette palette;
	for (auto role : { QPalette::WindowText, QPalette::Text, QPalette::ButtonText, QPalette::ToolTipText })
	{
		palette.setColor(role, t.ink);
		palette.setColor(QPalette::Disabled, role, t.muted);
	}
	for (auto role : { QPalette::Base, QPalette::Button, QPalette::ToolTipBase }) palette.setColor(role, t.surface);
	palette.setColor(QPalette::Window, t.base);
	palette.setColor(QPalette::AlternateBase, t.base);
	palette.setColor(QPalette::PlaceholderText, t.muted);
	palette.setColor(QPalette::Highlight, t.chosen);
	palette.setColor(QPalette::HighlightedText, t.ink);
	palette.setColor(QPalette::Link, t.sign);
	QApplication::setPalette(palette);

	QString style(styleSheet);
	const std::pair<const char*, QColor> names[] = { { "@fill", t.fill }, { "@line", t.line }, { "@surface", t.surface }, { "@ink", t.ink },
		{ "@second", t.second }, { "@muted", t.muted }, { "@chosen", t.chosen }, { "@gold", t.gold }, { "@bright", t.bright },
		{ "@violet", t.violet }, { "@scroll", faded(t.muted, .5) } };
	for (const auto& [name, color] : names)
		style.replace(name, QString("rgba(%1,%2,%3,%4)").arg(color.red()).arg(color.green()).arg(color.blue()).arg(color.alpha()));
	qApp->setStyleSheet(style);
}

void paintBackdrop(QPainter& painter, const QWidget* surface)
{
	static QPixmap kept;
	static bool keptDark = false;
	const auto ratio = surface->devicePixelRatioF();
	const auto size = surface->size() * ratio;
	const bool on = theme().dark;
	if (kept.size() != size || keptDark != on)
	{
		kept = QPixmap(size);
		keptDark = on;
		QPainter p(&kept);
		p.fillRect(kept.rect(), theme().base);
		p.scale(size.width(), size.height());
		const auto glow = [&](double x, double y, double radius, QColor tint) {
			QRadialGradient gradient(x, y, radius);
			gradient.setColorAt(0, tint);
			tint.setAlpha(0);
			gradient.setColorAt(1, tint);
			p.fillRect(QRectF(0, 0, 1, 1), gradient);
		};
		glow(.08, .04, .62, on ? "#1a2035" : "#e2e7f6");
		glow(.94, .18, .48, on ? "#151725" : "#edf0f7");
		glow(.19, .98, .38, on ? "#101423" : "#edf0f7");
		glow(.81, .96, .48, on ? "#2a2115" : "#fbecd0");
	}
	painter.drawPixmap(surface->rect(), kept);
}
