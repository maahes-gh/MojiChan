#include "readerstyle.h"
#include "theme.h"
#include <QAbstractItemView>
#include <QDateTime>
#include <QEvent>
#include <QPainter>
#include <QScrollBar>
#include <QStyleOption>
#include <QStyledItemDelegate>
#include <QStylePainter>
#include <QTextBlock>
#include <QTextLayout>
#include <cmath>

namespace
{
	constexpr int LetterTime = 26, FadeTime = 240; // 案内文の1文字ごとの間隔と、1文字が現れる時間

	// 抽出元の種類を、色と形の両方で示します。
	class SourceDelegate final : public QStyledItemDelegate
	{
	public:
		using QStyledItemDelegate::QStyledItemDelegate;
		void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
		{
			painter->save();
			const auto& t = theme();
			if (option.state & (QStyle::State_Selected | QStyle::State_MouseOver)) painter->fillRect(option.rect, t.chosen);
			painter->setRenderHint(QPainter::Antialiasing);
			const auto kind = index.data(ReaderComboBox::Mark).toInt();
			const QPointF middle(option.rect.left() + 15, option.rect.center().y() + 1);
			const auto color = kind == ReaderComboBox::Suggested ? t.sign : kind == ReaderComboBox::Body ? t.sky : kind == ReaderComboBox::Name ? t.violet : t.muted;
			painter->setPen(QPen(color, 1.5));
			painter->setBrush(kind == ReaderComboBox::Other ? Qt::NoBrush : QBrush(color));
			if (kind == ReaderComboBox::Name) painter->drawRoundedRect(QRectF(middle - QPointF(3.4, 3.4), QSizeF(6.8, 6.8)), 1.5, 1.5);
			else painter->drawEllipse(middle, kind == ReaderComboBox::Other ? 3.2 : 3.8, kind == ReaderComboBox::Other ? 3.2 : 3.8);
			painter->setPen(t.ink);
			const auto area = option.rect.adjusted(28, 0, -8, 0);
			painter->drawText(area, Qt::AlignVCenter | Qt::AlignLeft,
				option.fontMetrics.elidedText(index.data().toString(), Qt::ElideRight, area.width()));
			painter->restore();
		}
	};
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
	auto* mark = findChild<Wordmark*>("wordmark");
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

void ReaderSurface::paintEvent(QPaintEvent*)
{
	QPainter painter(this);
	paintBackdrop(painter, this);
}

ReaderComboBox::ReaderComboBox(QWidget* parent) : Choice(parent), connected(this, 900, [this] { update(); }) {}

void ReaderComboBox::showMarks() { view()->setItemDelegate(new SourceDelegate(view())); }

void ReaderComboBox::showNameOnly(const QString& text)
{
	nameOnly = true;
	emptyText = text;
	connect(model(), &QAbstractItemModel::rowsInserted, this, [this] { updateMode(); connected.run(isVisible() ? 900 : 0); });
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
	const auto& t = theme();
	if (nameOnly && count() < 2)
	{
		QPainter painter(this);
		if (!count())
		{
			painter.setPen(t.muted);
			painter.drawText(rect().adjusted(13, 0, -6, 0), Qt::AlignVCenter | Qt::AlignLeft,
				fontMetrics().elidedText(emptyText, Qt::ElideRight, width() - 19));
			return;
		}
		// 接続すると水色の印が弾み、輪が1度だけ広がります。切断すると印ごと消えます。
		painter.setRenderHint(QPainter::Antialiasing);
		const double ms = connected.now();
		const QPointF middle(18, height() / 2. + .5);
		const double ring = stage(ms, 140, 760, Ease::Enter), size = 4 * stage(ms, 0, 420, Ease::Pop), come = stage(ms, 60, 420, Ease::Enter);
		painter.setPen(QPen(faded(t.sky, 1 - ring), 1.6));
		painter.drawEllipse(middle, 4 + 9 * ring, 4 + 9 * ring);
		painter.setPen(Qt::NoPen);
		painter.setBrush(t.sky);
		painter.drawEllipse(middle, size, size);
		painter.setPen(faded(t.ink, come));
		painter.drawText(QRectF(rect()).adjusted(31 + 10 * (1 - come), 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft,
			fontMetrics().elidedText(currentText(), Qt::ElideRight, width() - 37));
		return;
	}
	QStylePainter painter(this);
	QStyleOptionComboBox option;
	initStyleOption(&option);
	const auto brief = currentData(ShortText).toString();
	if (!brief.isEmpty()) option.currentText = brief;
	painter.setPen(t.ink);
	painter.drawComplexControl(QStyle::CC_ComboBox, option);
	painter.drawControl(QStyle::CE_ComboBoxLabel, option);
	paintArrow(painter);
}

ReaderText::ReaderText(QWidget* parent) : QPlainTextEdit(parent),
	typing(this, 0, [this] { if (document()->isEmpty()) viewport()->update(hintArea.isEmpty() ? viewport()->rect() : hintArea); }),
	travel(this, 1, [this] { viewport()->update(ribbonArea()); }),
	letters(this, 0, [this] { revealLetters(); })
{}

void ReaderText::changeEvent(QEvent* event)
{
	QPlainTextEdit::changeEvent(event);
	// 配色を設定すると本文欄の文字サイズが描画領域に引き継がれなくなるため、ここで合わせます。
	if (event->type() == QEvent::FontChange) viewport()->setFont(font());
}

void ReaderText::setHint(const QString& text)
{
	if (text == hint) return;
	hint = text;
	hintArea = {};
	setAccessibleDescription(text);
	typeHint();
}

void ReaderText::typeHint() { if (isVisible()) typing.run(hint.size() * LetterTime + FadeTime + 1900); }

void ReaderText::showEvent(QShowEvent* event)
{
	QPlainTextEdit::showEvent(event);
	// 起動に時間がかかっても、文字送りは画面が見えてから始めます。
	if (!event->spontaneous() && document()->isEmpty()) typeHint();
}

QRect ReaderText::ribbonArea() const { return { 0, 0, 16, viewport()->height() }; }

void ReaderText::settle()
{
	finishLetters();
	auto last = document()->lastBlock();
	while (last.isValid() && last.text().trimmed().isEmpty()) last = last.previous();
	now = { last.isValid() ? last.blockNumber() : -1, last.isValid() ? last.blockNumber() : -1 };
	before = now;
	travel.set(1);
}

void ReaderText::arrived(int characters)
{
	finishLetters();
	const int end = document()->characterCount() - 1;
	auto last = document()->findBlock(end), first = document()->findBlock(qMax(0, end - characters));
	while (last.blockNumber() > first.blockNumber() && last.text().trimmed().isEmpty()) last = last.previous();
	while (first.blockNumber() < last.blockNumber() && first.text().trimmed().isEmpty()) first = first.next();
	before = now;
	now = { first.blockNumber(), last.blockNumber() };
	// 早送りのように続けて届く間は、動きを省いてすぐ読めるようにします。
	const auto time = QDateTime::currentMSecsSinceEpoch();
	const bool calm = time - lastArrival > 450 && isVisible() && animated();
	lastArrival = time;
	fresh = QTextCursor(first);
	fresh.setPosition(last.position() + last.length() - 1, QTextCursor::KeepAnchor);
	const int length = fresh.selectionEnd() - fresh.selectionStart();
	travel.set(0);
	travel.go(1, calm ? 460 : 0, Ease::Clock);
	if (!calm || length > 400) return;
	letters.set(0);
	letters.go(1, qBound(260, 180 + length * 9, 620), Ease::Clock);
}

void ReaderText::finishLetters()
{
	if (!document()->isEmpty()) typing.stop();
	if (letters.state() != QAbstractAnimation::Running) return;
	letters.stop();
	dressLetters(1);
}

void ReaderText::revealLetters() { dressLetters(letters.now()); }

// 文字を10組に分け、前の組から順に濃くします。変えるのは表示の書式だけで、文書そのものは書き換えません。
// 選択範囲として重ねると、境目の文字が先に見えてしまうため、構文の色分けと同じ方法で書式を付けます。
void ReaderText::dressLetters(double part)
{
	const int start = fresh.selectionStart(), end = fresh.selectionEnd(), length = end - start;
	if (!length) return;
	constexpr int groups = 10;
	for (auto block = document()->findBlock(start); block.isValid() && block.position() < end; block = block.next())
	{
		QVector<QTextLayout::FormatRange> ranges;
		for (int i = 0; i < groups && part < 1; ++i)
		{
			const int from = qMax(start + length * i / groups, block.position());
			const int to = qMin(start + length * (i + 1) / groups, block.position() + block.length() - 1);
			const double shown = stage(part, i * .55 / groups, .45, Ease::Enter);
			if (from >= to || shown >= 1) continue;
			QTextCharFormat format;
			format.setForeground(faded(theme().ink, shown));
			ranges << QTextLayout::FormatRange{ from - block.position(), to - from, format };
		}
		block.layout()->setFormats(ranges);
	}
	document()->markContentsDirty(start, length);
}

void ReaderText::paintEvent(QPaintEvent* event)
{
	QPlainTextEdit::paintEvent(event);
	QPainter painter(viewport());
	painter.setRenderHint(QPainter::Antialiasing);
	if (document()->isEmpty()) paintHint(painter);
	else if (event->rect().left() < ribbonArea().right()) paintRibbon(painter);
}

// 進む側の端が先に伸び、あとから反対の端が追いつきます。
void ReaderText::paintRibbon(QPainter& painter)
{
	const auto visible = firstVisibleBlock().blockNumber();
	if (now.first < 0 || qAbs(now.first - visible) > 300) return; // 離れた場所の計算は重いので、見えないときは省きます。
	const auto edge = [this](int number, bool bottom) {
		const auto box = blockBoundingGeometry(document()->findBlockByNumber(number)).translated(contentOffset());
		return bottom ? box.bottom() - 4 : box.top() + 4;
	};
	double top = edge(now.first, false), bottom = edge(now.last, true);
	if (travel.now() < 1 && before.first >= 0 && qAbs(before.first - visible) <= 300)
	{
		bottom = mix(edge(before.last, true), bottom, stage(travel.now(), 0, .6, Ease::Enter));
		top = mix(edge(before.first, false), top, stage(travel.now(), .1, .9, Ease::Glide));
	}
	else if (travel.now() < 1) bottom = mix(top, bottom, stage(travel.now(), 0, .8, Ease::Enter));
	if (bottom < 0 || top > viewport()->height()) return;
	QLinearGradient colors(0, top, 0, bottom);
	colors.setColorAt(0, theme().violet);
	colors.setColorAt(1, theme().sky);
	painter.setPen(Qt::NoPen);
	painter.setBrush(colors);
	painter.drawRoundedRect(QRectF(QPointF(8, top), QPointF(11, bottom)), 1.5, 1.5);
}

void ReaderText::paintHint(QPainter& painter)
{
	const bool moving = typing.state() == QAbstractAnimation::Running;
	const double ms = moving ? typing.now() : 1e9;
	const double margin = document()->documentMargin();
	const int shown = qBound(0, int(ms / LetterTime) + 1, hint.size());
	const int settled = qBound(0, int((ms - FadeTime) / LetterTime), hint.size());
	QVector<QTextLayout::FormatRange> ranges;
	const auto colored = [&](int from, int count, double part) {
		QTextCharFormat format;
		format.setForeground(faded(theme().second, part));
		if (count > 0) ranges << QTextLayout::FormatRange{ from, count, format };
	};
	colored(0, settled, 1);
	for (int i = settled; i < shown; ++i) colored(i, 1, stage(ms, i * LetterTime, FadeTime, Ease::Enter));
	colored(shown, hint.size() - shown, 0);
	QTextLayout layout(hint, font());
	layout.setFormats(ranges);
	QTextOption option;
	option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
	layout.setTextOption(option);
	layout.beginLayout();
	double y = 0;
	for (auto line = layout.createLine(); line.isValid(); line = layout.createLine())
	{
		line.setLineWidth(qMax(40., viewport()->width() - 2 * margin));
		line.setPosition({ 0, y });
		y += line.height();
	}
	layout.endLayout();
	hintArea = { 0, 0, viewport()->width(), int(std::ceil(margin + y)) + 1 };
	const QPointF corner(margin, margin);
	layout.draw(&painter, corner);
	// 読み物の画面にある「次へ」の印。3度弾んでから止まります。
	const double after = ms - hint.size() * LetterTime - FadeTime;
	if (after < 0 || hint.isEmpty()) return;
	const auto line = layout.lineForTextPosition(hint.size() - 1);
	const double size = fontMetrics().height() * .17, come = stage(after, 0, 260, Ease::Enter);
	const QPointF tip = corner + QPointF(line.cursorToX(hint.size()) + size * 2.6, line.y() + line.ascent() - size * .2 - size * 1.5 * std::abs(swing(after, 800, 1900)) * come);
	painter.setPen(Qt::NoPen);
	painter.setBrush(faded(theme().gold, come));
	painter.drawPolygon(QPolygonF() << tip << tip + QPointF(-size, -size * 1.5) << tip + QPointF(size, -size * 1.5));
}
