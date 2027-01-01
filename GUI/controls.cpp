#include "controls.h"
#include "theme.h"
#include <QApplication>
#include <QBoxLayout>
#include <QMainWindow>
#include <QPainter>
#include <QPainterPath>
#include <QRadioButton>
#include <QStyle>
#include <QStyleOption>
#include <QWheelEvent>
#include <cmath>
#include <qt_windows.h>
#include <dwmapi.h>

namespace
{
	double farthest(const QRectF& area, QPointF from)
	{
		return std::hypot(qMax(from.x() - area.left(), area.right() - from.x()), qMax(from.y() - area.top(), area.bottom() - from.y()));
	}

	// 「∨」の形の矢印。tipが負なら上を向き、0なら平らになります。
	void drawArrow(QPainter& painter, QPointF middle, double half, double tip, const QColor& color, double width)
	{
		painter.setRenderHint(QPainter::Antialiasing);
		painter.setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
		painter.drawPolyline(QPolygonF() << middle + QPointF(-half, -tip) << middle + QPointF(0, tip) << middle + QPointF(half, -tip));
	}
}

void drawTick(QPainter& painter, const QPolygonF& points, double part, const QColor& color, double width)
{
	if (part <= 0) return;
	QPainterPath path;
	path.addPolygon(points);
	// 破線の1本目を伸ばして、線が描かれていくように見せます。長さの単位は線の太さです。
	QPen pen(color, width, Qt::CustomDashLine, Qt::RoundCap, Qt::RoundJoin);
	const double length = path.length() / width;
	pen.setDashPattern({ qMax(.01, length * part), length + 9 });
	painter.strokePath(path, pen);
}

Button::Button(const QString& text, QWidget* parent) : QPushButton(text, parent),
	spread(this, 0, [this] { update(); }), glow(this, 0, [this] { update(); }),
	ring(this, 1, [this] { update(); }), gleam(this, 1, [this] { update(); })
{}

void Button::shine()
{
	gleam.set(0);
	gleam.go(1, 900, Ease::Glide);
}

void Button::setPrimary(bool primary)
{
	if (property("primary").toBool() == primary && property("primary").isValid()) return;
	setProperty("primary", primary);
	style()->unpolish(this);
	style()->polish(this);
	if (primary && isVisible()) shine();
}

void Button::enterEvent(QEvent* event)
{
	entered = mapFromGlobal(QCursor::pos());
	spread.set(0);
	spread.go(1, 460, Ease::Enter);
	glow.set(1);
	QPushButton::enterEvent(event);
}

void Button::leaveEvent(QEvent* event)
{
	glow.go(0, 200, Ease::Leave);
	QPushButton::leaveEvent(event);
}

void Button::mousePressEvent(QMouseEvent* event)
{
	touched = event->localPos();
	ring.set(0);
	ring.go(1, 560, Ease::Enter);
	QPushButton::mousePressEvent(event);
}

void Button::paintEvent(QPaintEvent* event)
{
	QPushButton::paintEvent(event);
	const bool lit = isEnabled() && glow.now() > 0;
	if (!lit && !isDown() && ring.now() >= 1 && gleam.now() >= 1) return;
	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing);
	painter.setPen(Qt::NoPen);
	const auto area = QRectF(rect()).adjusted(1, 1, -1, -1);
	QPainterPath shape;
	shape.addRoundedRect(area, 5, 5);
	painter.setClipPath(shape);
	const auto& t = theme();
	const auto circle = [&](QPointF from, double part, const QColor& color) {
		painter.setBrush(color);
		const double size = farthest(area, from) * part;
		painter.drawEllipse(from, size, size);
	};
	if (lit) circle(entered, spread.now(), faded(t.fill, glow.now()));
	if (isDown()) painter.fillRect(area, t.fill);
	if (ring.now() < 1) circle(touched, ring.now(), faded(t.hover, 1 - ring.now()));
	if (gleam.now() < 1)
	{
		const double wide = area.height() * 1.6, at = mix(-wide, area.width() + wide, gleam.now());
		QLinearGradient light(at - wide / 2, 0, at + wide / 2, area.height() * .4);
		light.setColorAt(0, QColor(255, 255, 255, 0));
		light.setColorAt(.5, QColor(255, 255, 255, 130));
		light.setColorAt(1, QColor(255, 255, 255, 0));
		painter.fillRect(area, light);
	}
}

Check::Check(const QString& text, QWidget* parent) : QCheckBox(text, parent), tick(this, 0, [this] { update(); })
{
	connect(this, &QCheckBox::toggled, this, [this](bool on) {
		tick.go(on, !isVisible() ? 0 : on ? 380 : 140, on ? Ease::Clock : Ease::Leave);
	});
}

QSize Check::sizeHint() const
{
	const int text = fontMetrics().horizontalAdvance(this->text());
	return { text ? text + 32 : 22, qMax(30, fontMetrics().height() + 6) };
}

void Check::paintEvent(QPaintEvent*)
{
	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing);
	const auto& t = theme();
	const QRectF box(1.5, height() / 2. - 9, 18, 18);
	painter.setPen(QPen(underMouse() ? t.ink : t.muted, 1));
	painter.setBrush(t.fill);
	painter.drawRoundedRect(box, 5, 5);
	if (tick.now() > 0)
	{
		const double grown = isChecked() ? stage(tick.now(), 0, .8, Ease::Pop) : tick.now();
		const double drawn = isChecked() ? stage(tick.now(), .3, .7, Ease::Enter) : tick.now();
		const double half = 9 * grown;
		painter.setBrush(t.chosen);
		painter.setPen(QPen(t.violet, 1));
		painter.drawRoundedRect(QRectF(box.center() - QPointF(half, half), QSizeF(2 * half, 2 * half)), 5, 5);
		const auto corner = box.topLeft();
		drawTick(painter, QPolygonF() << corner + QPointF(4.4, 9.4) << corner + QPointF(7.7, 12.6) << corner + QPointF(13.6, 5.8),
			drawn, isEnabled() ? t.ink : t.muted);
	}
	if (hasFocus())
	{
		painter.setPen(QPen(t.ink, 1.5));
		painter.setBrush(Qt::NoBrush);
		painter.drawRoundedRect(box.adjusted(-1, -1, 1, 1), 6, 6);
	}
	painter.setPen(isEnabled() ? t.ink : t.muted);
	painter.drawText(rect().adjusted(28, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft, text());
}

Choice::Choice(QWidget* parent) : QComboBox(parent), open(this, 0, [this] { update(); }) {}

void Choice::showPopup()
{
	open.go(1, 260, Ease::Enter);
	QComboBox::showPopup();
}

void Choice::hidePopup()
{
	if (open.now() > 0) open.go(0, 200, Ease::Enter);
	QComboBox::hidePopup();
}

void Choice::wheelEvent(QWheelEvent* event) { event->ignore(); }

void Number::wheelEvent(QWheelEvent* event) { event->ignore(); }

void Choice::paintEvent(QPaintEvent* event)
{
	QComboBox::paintEvent(event);
	QPainter painter(this);
	paintArrow(painter);
}

void Choice::paintArrow(QPainter& painter)
{
	drawArrow(painter, { width() - 16., height() / 2. }, 4, mix(2, -2, open.now()), isEnabled() ? theme().ink : theme().muted, 1.6);
}

void Number::paintEvent(QPaintEvent* event)
{
	QSpinBox::paintEvent(event);
	QStyleOptionSpinBox option;
	initStyleOption(&option);
	QPainter painter(this);
	for (const auto part : { QStyle::SC_SpinBoxUp, QStyle::SC_SpinBoxDown })
	{
		const bool up = part == QStyle::SC_SpinBoxUp;
		const bool usable = isEnabled() && (stepEnabled() & (up ? StepUpEnabled : StepDownEnabled));
		const QPointF middle = QRectF(style()->subControlRect(QStyle::CC_SpinBox, &option, part, this)).center();
		drawArrow(painter, middle, 3, up ? -1.5 : 1.5, usable ? theme().ink : faded(theme().muted, .6), 1.4);
	}
}

Segments::Segments(QWidget* parent) : QWidget(parent), left(this, 0, [this] { update(); }), right(this, 0, [this] { update(); })
{
	auto* row = new QHBoxLayout(this);
	row->setContentsMargins(0, 0, 0, 0);
	row->setSpacing(0);
}

void Segments::add(const QString& name)
{
	const int index = all.size();
	auto* button = new QRadioButton(name, this);
	button->setChecked(!index);
	button->setFocusPolicy(Qt::TabFocus); // 枠は、キーボードで選ぶときだけ必要です。
	all << button;
	layout()->addWidget(button);
	connect(button, &QAbstractButton::toggled, this, [this, index](bool on) {
		if (!on) return;
		const bool forward = index > last;
		last = index;
		follow(isVisible());
		if (changed) changed(index, forward);
	});
}

void Segments::follow(bool slowly)
{
	if (all.isEmpty()) return;
	const auto* button = all.at(last);
	const double from = button->x(), to = button->x() + button->width();
	const bool forward = from > left.now();
	left.go(from, !slowly ? 0 : forward ? 460 : 260, Ease::Enter);
	right.go(to, !slowly ? 0 : forward ? 260 : 460, Ease::Enter);
}

void Segments::resizeEvent(QResizeEvent* event)
{
	QWidget::resizeEvent(event);
	layout()->activate();
	follow(false);
}

void Segments::paintEvent(QPaintEvent*)
{
	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing);
	const auto& t = theme();
	painter.setPen(QPen(t.line, 1));
	painter.setBrush(t.fill);
	painter.drawRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), 6, 6);
	painter.setPen(QPen(t.violet, 1));
	painter.setBrush(t.chosen);
	painter.drawRoundedRect(QRectF(QPointF(left.now() + .5, .5), QPointF(right.now() - .5, height() - .5)), 6, 6);
}

GameList::GameList(QWidget* parent) : QListView(parent), travel(this, 1, [this] { viewport()->update(); })
{
	setMouseTracking(true);
}

void GameList::currentChanged(const QModelIndex& now, const QModelIndex& before)
{
	QListView::currentChanged(now, before);
	from = before;
	travel.set(0);
	travel.go(1, isVisible() ? 380 : 0, Ease::Clock);
}

void GameList::paintEvent(QPaintEvent* event)
{
	const auto now = currentIndex();
	if (now.isValid() && !isRowHidden(now.row()))
	{
		const auto to = visualRect(now);
		// 進む側の端を先に動かします。前の行がなければ、その場で中央から開きます。
		const bool moved = from.isValid() && !isRowHidden(from.row());
		const auto start = moved ? visualRect(from) : QRect(to.left(), to.center().y(), to.width(), 0);
		const double first = stage(travel.now(), 0, .6, Ease::Enter), second = stage(travel.now(), 0, 1, Ease::Enter);
		const bool down = to.top() > start.top();
		const double top = mix(start.top(), to.top(), moved && !down ? first : second);
		const double bottom = mix(start.bottom(), to.bottom(), !moved || down ? first : second);
		QPainter painter(viewport());
		painter.setRenderHint(QPainter::Antialiasing);
		const auto& t = theme();
		painter.setPen(QPen(t.violet, 1));
		painter.setBrush(t.chosen);
		painter.drawRoundedRect(QRectF(QPointF(to.left() + .5, top + .5), QPointF(to.right() + .5, bottom + .5)), 6, 6);
	}
	QListView::paintEvent(event);
}

namespace { const QString title = "MojiChan."; }

Wordmark::Wordmark(QWidget* parent) : QWidget(parent), rise(this, 2000, [this] { update(); }), hop(this, 2000, [this] { update(); })
{
	QFont font("Segoe UI", 18, QFont::Bold);
	font.setLetterSpacing(QFont::AbsoluteSpacing, -0.8);
	setFont(font);
	setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

QSize Wordmark::sizeHint() const { return { fontMetrics().horizontalAdvance(title) + 8, fontMetrics().height() + 12 }; }

void Wordmark::play() { rise.run(1200); }

void Wordmark::enterEvent(QEvent* event)
{
	if (hop.state() != QAbstractAnimation::Running && rise.state() != QAbstractAnimation::Running) hop.run(760);
	QWidget::enterEvent(event);
}

void Wordmark::paintEvent(QPaintEvent*)
{
	QPainter painter(this);
	painter.setFont(font());
	const auto metrics = QFontMetricsF(font());
	const double base = (height() + metrics.ascent() - metrics.descent()) / 2;
	double x = 0;
	for (int i = 0; i < title.size(); ++i)
	{
		const bool dot = i == title.size() - 1;
		const double jump = stage(hop.now(), i * 38, 440, Ease::Clock);
		double y = -7 * std::sin(3.14159 * eased(Ease::Enter, jump)), shown = 1;
		if (dot)
		{
			// 文字がそろってから、点が落ちて弾みます。
			const double fall = rise.now() - 430;
			shown = fall > 0;
			y -= 17 * std::abs(swing(fall, 420, 700));
		}
		else
		{
			shown = stage(rise.now(), i * 42, 420, Ease::Enter);
			y += 13 * (1 - shown);
		}
		painter.setPen(faded(dot ? theme().gold : theme().ink, shown));
		painter.drawText(QPointF(x, base + y), title.mid(i, 1));
		x += metrics.horizontalAdvance(title.mid(i, 1));
	}
}

Notice::Notice(QWidget* parent) : QLabel(parent), clock(this, 1000, [this] { update(); }) {}

void Notice::say(const QString& text, Kind next)
{
	const bool fresh = text != this->text() && !text.isEmpty();
	kind = next;
	setText(text);
	setAccessibleName(text);
	if (fresh) clock.run(600);
	else update();
}

void Notice::paintEvent(QPaintEvent* event)
{
	if (kind == Plain || text().isEmpty()) return QLabel::paintEvent(event);
	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing);
	const auto& t = theme();
	const auto color = kind == Alarm ? t.alarm : t.ink;
	const QPointF middle(10, height() / 2.);
	const double drawn = stage(clock.now(), 120, 380, Ease::Enter);
	if (kind == Done)
	{
		const double size = 9 * stage(clock.now(), 0, 420, Ease::Pop);
		painter.setPen(Qt::NoPen);
		painter.setBrush(t.chosen);
		painter.drawEllipse(middle, size, size);
		drawTick(painter, QPolygonF() << middle + QPointF(-4, .4) << middle + QPointF(-1, 3.4) << middle + QPointF(4.4, -3.2), drawn, color, 1.8);
	}
	else
	{
		painter.setPen(QPen(color, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
		painter.drawPolygon(QPolygonF() << middle + QPointF(0, -7) << middle + QPointF(8, 7) << middle + QPointF(-8, 7));
		painter.drawLine(middle + QPointF(0, -2), middle + QPointF(0, 2));
		painter.drawPoint(middle + QPointF(0, 4.6));
	}
	painter.setPen(faded(color, drawn));
	const QRectF area = QRectF(rect()).adjusted(26 - 6 * (1 - drawn), 0, 0, 0);
	painter.drawText(area, Qt::AlignVCenter | Qt::AlignLeft, fontMetrics().elidedText(text(), Qt::ElideRight, int(area.width())));
}

namespace
{
	// 変わる前と後の絵を持ち、動きが終わると消える覆い
	class Veil final : public QWidget
	{
	public:
		using Draw = std::function<void(QPainter&, const Veil&, double part)>;
		Veil(QWidget* over, QPixmap before, int ms, Ease ease, Draw draw) : QWidget(over),
			before(std::move(before)), after(over->grab()), draw(std::move(draw)), motion(this, 0, [this] { update(); })
		{
			setAttribute(Qt::WA_OpaquePaintEvent);
			setAttribute(Qt::WA_TransparentForMouseEvents);
			setGeometry(over->rect());
			raise();
			show();
			motion.go(1, ms, ease, [this] { deleteLater(); hide(); });
		}
		const QPixmap before, after;

	protected:
		void paintEvent(QPaintEvent*) override
		{
			QPainter painter(this);
			draw(painter, *this, motion.now());
		}

	private:
		Draw draw;
		Motion motion;
	};

	// 前の動きの途中で次に移るときは、古い覆いが新しい画面に写り込まないように片付けます。
	void clearVeils(QWidget* window)
	{
		for (auto* child : window->findChildren<QWidget*>()) if (auto* veil = dynamic_cast<Veil*>(child)) veil->hide(), veil->deleteLater();
	}

	void fadeIn(QWidget* window, int ms)
	{
		if (!animated()) return;
		window->setWindowOpacity(0);
		auto* motion = new QVariantAnimation(window);
		motion->setStartValue(0.);
		motion->setEndValue(1.);
		motion->setDuration(ms);
		QObject::connect(motion, &QVariantAnimation::valueChanged, window, [window](const QVariant& part) {
			window->setWindowOpacity(eased(Ease::Enter, part.toDouble()));
		});
		motion->start(QAbstractAnimation::DeleteWhenStopped);
	}

	class Opening final : public QObject
	{
	public:
		using QObject::QObject;
		bool eventFilter(QObject* object, QEvent* event) override
		{
			if (event->type() != QEvent::Show || !object->isWidgetType()) return false;
			auto* widget = static_cast<QWidget*>(object);
			if (!widget->isWindow()) return false;
			const auto type = widget->windowType();
			if (type == Qt::Window || type == Qt::Dialog) Scene::paintTitleBar(widget);
			if (type == Qt::Popup) fadeIn(widget, 160);
			else if (type == Qt::Dialog) fadeIn(widget, 200);
			return false;
		}
	};
}

void Scene::install() { qApp->installEventFilter(new Opening(qApp)); }

void Scene::paintTitleBar(QWidget* window)
{
	if (QGuiApplication::platformName() != "windows") return;
	const auto handle = reinterpret_cast<HWND>(window->winId());
	const auto& t = theme();
	const BOOL dark = t.dark;
	DwmSetWindowAttribute(handle, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));
	// Windows 11では帯の色も画面の上端に合わせます。対応しないWindowsでは何も起きません。
	const QColor color = !qobject_cast<QMainWindow*>(window) ? t.base : t.dark ? "#161b2c" : "#e7ebf8";
	const COLORREF caption = RGB(color.red(), color.green(), color.blue());
	DwmSetWindowAttribute(handle, 35 /* DWMWA_CAPTION_COLOR */, &caption, sizeof(caption));
}

void Scene::reveal(const QList<QWidget*>& windows, QPoint point, const std::function<void()>& change)
{
	const bool moving = animated();
	QList<QPixmap> before;
	if (moving) for (auto* window : windows)
	{
		before << window->grab();
		clearVeils(window);
	}
	change();
	if (!moving) return;
	for (int i = 0; i < windows.size(); ++i)
	{
		const QPointF from = windows.at(i)->mapFromGlobal(point);
		new Veil(windows.at(i), before.at(i), 700, Ease::Reveal, [from](QPainter& painter, const Veil& veil, double part) {
			painter.drawPixmap(0, 0, veil.before);
			QPainterPath circle;
			const double size = farthest(veil.rect(), from) * part;
			circle.addEllipse(from, size, size);
			painter.setClipPath(circle);
			painter.drawPixmap(0, 0, veil.after);
		});
	}
}

void Scene::slide(QWidget* page, bool forward, const std::function<void()>& change)
{
	if (!page->isVisible() || !animated()) return change();
	const auto before = page->grab();
	clearVeils(page);
	change();
	new Veil(page, before, 420, Ease::Clock, [way = forward ? 1 : -1](QPainter& painter, const Veil& veil, double part) {
		painter.fillRect(veil.rect(), theme().base);
		const double gone = stage(part, 0, .4, Ease::Leave), come = stage(part, .25, .75, Ease::Enter);
		painter.setOpacity(1 - gone);
		painter.drawPixmap(QPointF(-18 * way * gone, 0), veil.before);
		painter.setOpacity(come);
		painter.drawPixmap(QPointF(26 * way * (1 - come), 0), veil.after);
	});
}
