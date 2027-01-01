#include "attachprocessdialog.h"
#include "controls.h"
#include "theme.h"
#include <QLabel>
#include <QPainter>
#include <QScrollBar>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QVBoxLayout>

extern const char* SELECT_PROCESS;
extern const char* ATTACH_INFO;
extern const char* HIDE_NO_TITLE_PROCESS;

namespace
{
	constexpr bool IS_64 = sizeof(void*) == 8;
	enum Role { Id = Qt::UserRole, Is64, Windowed, Detail, Path };

	// ゲームの題名を大きく、実行ファイル名などを2行目に小さく描きます。
	class ProcessDelegate final : public QStyledItemDelegate
	{
	public:
		using QStyledItemDelegate::QStyledItemDelegate;

		QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex&) const override
		{
			return { 200, option.fontMetrics.height() + QFontMetrics(smaller(option.font)).height() + 18 };
		}

		void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
		{
			auto item = option;
			initStyleOption(&item, index);
			const auto icon = ProcessList::iconFor(index.data(Path).toString());
			painter->save();
			const auto& t = theme();
			// 選んだ行の帯は一覧の側で描きます。ここではカーソルのある行だけを淡く塗ります。
			if ((item.state & QStyle::State_MouseOver) && !(item.state & QStyle::State_Selected))
			{
				painter->setRenderHint(QPainter::Antialiasing);
				painter->setPen(Qt::NoPen);
				painter->setBrush(t.fill);
				painter->drawRoundedRect(item.rect, 6, 6);
			}
			auto area = item.rect.adjusted(12, 8, -12, -8);
			icon.paint(painter, QRect(area.left(), item.rect.center().y() - 13, 28, 28));
			area.setLeft(area.left() + 40);
			painter->setPen(t.ink);
			painter->drawText(area, Qt::AlignLeft | Qt::AlignTop,
				item.fontMetrics.elidedText(index.data().toString(), Qt::ElideRight, area.width()));
			const auto font = smaller(item.font);
			painter->setFont(font);
			painter->setPen(t.second);
			painter->drawText(area, Qt::AlignLeft | Qt::AlignBottom,
				QFontMetrics(font).elidedText(index.data(Detail).toString(), Qt::ElideRight, area.width()));
			painter->restore();
		}

	private:
		static QFont smaller(QFont font)
		{
			if (font.pointSizeF() > 0) font.setPointSizeF(font.pointSizeF() * .85);
			else font.setPixelSize(font.pixelSize() * 85 / 100);
			return font;
		}
	};
}

AttachProcessDialog::AttachProcessDialog(QWidget* parent, std::vector<ProcessInfo> processes,
	std::function<std::vector<ProcessInfo>()> read) :
	QDialog(parent, Qt::WindowCloseButtonHint),
	model(this)
{
	ui.setupUi(this);
	setWindowTitle(SELECT_PROCESS);
	ui.label->setWordWrap(true);
	ui.processEdit->setPlaceholderText(u8"ゲーム名で絞り込む…");
	ui.processEdit->setAccessibleName(u8"ゲーム名で絞り込む");
	ui.processEdit->setClearButtonEnabled(true);
	ui.processList->setAccessibleName(u8"起動中のゲーム");
	ui.filterNoTitleCheckbox->setText(HIDE_NO_TITLE_PROCESS);
	ui.filterNoTitleCheckbox->setChecked(true);
	action = new Button(this);
	ui.buttonBox->addButton(action, QDialogButtonBox::AcceptRole);
	ui.buttonBox->addButton(new Button(u8"キャンセル", this), QDialogButtonBox::RejectRole);
	action->setDefault(true);
	layout()->setContentsMargins(20, 18, 20, 18);
	layout()->setSpacing(14);
	resize(640, 500);
	ui.processList->setModel(&model);
	ui.processList->setItemDelegate(new ProcessDelegate(ui.processList));
	ui.processList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
	ui.processList->verticalScrollBar()->setSingleStep(16);
	ui.processList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

	empty = new QLabel(ui.processList->viewport());
	empty->setObjectName("emptyList");
	empty->setAlignment(Qt::AlignCenter);
	empty->setWordWrap(true);
	empty->setTextFormat(Qt::PlainText);
	empty->setAttribute(Qt::WA_TransparentForMouseEvents);
	auto* center = new QVBoxLayout(ui.processList->viewport());
	center->addWidget(empty);

	updateList(processes);
	// 前に読んだゲームは先頭にあるので、起動していれば選んだ状態で開きます。
	if (!processes.empty() && processes.front().known && !ui.processList->isRowHidden(0)) select(0);
	updateAction();

	connect(ui.buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(ui.buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
	connect(ui.filterNoTitleCheckbox, &QCheckBox::toggled, this, [this] { applyFilters(); });
	connect(ui.processEdit, &QLineEdit::textChanged, this, [this] { applyFilters(); });
	connect(ui.processList->selectionModel(), &QItemSelectionModel::currentChanged, this, [this](const QModelIndex& now) {
		if (now.isValid() && now.data(Id).toUInt() != reviewed) notice.clear();
		updateAction();
	});
	connect(ui.processList, &QListView::doubleClicked, this, [this] { accept(); });

	if (read)
	{
		auto* timer = new QTimer(this);
		connect(timer, &QTimer::timeout, this, [this, read] { updateList(read()); });
		timer->start(1500);
	}
}

// 一覧にないゲームは、番号(プロセスID)を直接入力して選べます。
DWORD AttachProcessDialog::typedId() const
{
	const auto text = ui.processEdit->text().trimmed();
	const bool hex = text.startsWith("0x", Qt::CaseInsensitive);
	bool valid = false;
	const auto id = text.toULong(&valid, hex ? 16 : 10);
	return valid ? id : 0;
}

DWORD AttachProcessDialog::SelectedProcessId() const
{
	const auto current = ui.processList->currentIndex();
	if (current.isValid()) return current.data(Id).toUInt();
	return visible ? 0 : typedId();
}

int AttachProcessDialog::rowOf(DWORD processId) const
{
	for (int i = 0; processId && i < model.rowCount(); ++i)
		if (model.item(i)->data(Id).toUInt() == processId) return i;
	return -1;
}

void AttachProcessDialog::select(int row)
{
	const auto index = row < 0 ? QModelIndex() : model.index(row, 0);
	ui.processList->setCurrentIndex(index);
	if (index.isValid()) ui.processList->scrollTo(index);
}

bool AttachProcessDialog::needsOtherEdition() const
{
	const int row = rowOf(SelectedProcessId());
	return row >= 0 && model.item(row)->data(Is64).toBool() != IS_64;
}

void AttachProcessDialog::updateAction()
{
	const bool other = needsOtherEdition();
	const bool ready = SelectedProcessId() != 0;
	if (ready && !action->isEnabled() && isVisible()) action->shine();
	action->setEnabled(ready);
	action->setText(other ? u8"対応版を開く" : u8"決定");
	ui.label->setText(!notice.isEmpty() ? notice : other ? QString(u8"%1ビットのゲームです。次に開く専用の画面でも「決定」を押してください。")
		.arg(IS_64 ? 32 : 64) : QString(ATTACH_INFO));
}

void AttachProcessDialog::accept()
{
	if (SelectedProcessId()) QDialog::accept();
}

// 別の版で選ばれた行を表示します。ここでは接続せず、利用者の確認を待ちます。
void AttachProcessDialog::reviewSelection(DWORD processId)
{
	const int row = rowOf(processId);
	const bool found = row >= 0 && model.item(row)->data(Is64).toBool() == IS_64;
	reviewed = found ? processId : 0;
	notice = found ? u8"選んだゲームを引き継ぎました。ゲーム名を確かめて「決定」を押してください。"
		: u8"選んだゲームが見つかりません。起動しているか確かめて、選び直してください。";
	ui.processEdit->clear();
	applyFilters();
	select(found ? row : -1);
	updateAction();
}

// 変わった行だけを書き換え、選択とスクロールの位置を保ちます。新しいゲームは末尾に足します。
void AttachProcessDialog::updateList(const std::vector<ProcessInfo>& processes)
{
	const auto selected = ui.processList->currentIndex().data(Id).toUInt();
	QHash<DWORD, const ProcessInfo*> running;
	for (const auto& info : processes) running.insert(info.processId, &info);
	bool changed = false;
	// 終了したゲームが選ばれていたら、隣の行に移さず選択を外します。
	if (selected && !running.contains(selected)) select(-1);
	for (int i = model.rowCount() - 1; i >= 0; --i)
		if (!running.contains(model.item(i)->data(Id).toUInt()))
		{
			model.removeRow(i);
			changed = true;
		}
	for (const auto& info : processes)
	{
		const auto title = info.windowTitle.isEmpty() ? info.processName : info.windowTitle;
		QStringList detail;
		if (!info.windowTitle.isEmpty()) detail << info.processName;
		detail << (info.is64Bit ? u8"64ビット" : u8"32ビット");
		if (info.isRenderer) detail << u8"描画用";
		else if (info.windowTitle.isEmpty()) detail << u8"ウィンドウなし";
		if (info.known) detail << u8"前に読んだゲーム";
		const auto line = detail.join(u8"　");
		const int row = rowOf(info.processId);
		auto* item = row >= 0 ? model.item(row) : new QStandardItem;
		if (row >= 0 && item->text() == title && item->data(Detail).toString() == line) continue;
		changed = true;
		item->setText(title);
		item->setData(info.path, Path);
		item->setEditable(false);
		item->setToolTip(QString(u8"%1\nプロセスID: %2").arg(info.path.isEmpty() ? info.processName : info.path).arg(info.processId));
		item->setData(uint(info.processId), Id);
		item->setData(info.is64Bit, Is64);
		item->setData(!info.windowTitle.isEmpty() || info.isRenderer, Windowed);
		item->setData(line, Detail);
		if (row < 0) model.appendRow(item);
	}
	if (changed || !visible) applyFilters();
}

void AttachProcessDialog::applyFilters()
{
	const auto filter = ui.processEdit->text().trimmed();
	const auto typed = typedId();
	const bool windowOnly = ui.filterNoTitleCheckbox->isChecked();
	int exact = -1, only = -1;
	visible = 0;
	for (int i = 0; i < model.rowCount(); ++i)
	{
		const auto* item = model.item(i);
		const auto id = item->data(Id).toUInt();
		// 番号をちょうど入力したときと、引き継いだ候補は、ウィンドウがなくても表示します。
		const bool named = typed && id == typed;
		const bool matches = filter.isEmpty() || item->text().contains(filter, Qt::CaseInsensitive)
			|| item->data(Detail).toString().contains(filter, Qt::CaseInsensitive);
		const bool show = named || (matches && (!windowOnly || item->data(Windowed).toBool() || id == reviewed));
		ui.processList->setRowHidden(i, !show);
		if (!show) continue;
		if (named) exact = i;
		only = i;
		++visible;
	}
	const auto current = ui.processList->currentIndex();
	if (exact >= 0) select(exact);
	else if (!filter.isEmpty() && visible == 1) select(only);
	else if (current.isValid() && ui.processList->isRowHidden(current.row())) select(-1);
	empty->setVisible(!visible);
	empty->setText(typed ? QString(u8"番号%1のプログラムを直接選びます。").arg(typed)
		: !filter.isEmpty() ? QString(u8"「%1」に合うゲームは起動していません。").arg(filter)
		: QString(u8"ゲームを起動すると、ここに表示されます。"));
	updateAction();
}
