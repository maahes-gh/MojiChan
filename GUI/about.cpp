#include "about.h"
#include "controls.h"
#include "updates.h"
#include "version.h"
#include <QBoxLayout>
#include <QDesktopServices>
#include <QRegularExpression>
#include <QSettings>
#include <QTimer>
#include <QUrl>

AboutDialog::AboutDialog(QWidget* parent, QSettings& settings, const QString& credits) : QDialog(parent, Qt::WindowCloseButtonHint)
{
	setWindowTitle(u8"MojiChanについて");
	auto* rows = new QVBoxLayout(this);
	rows->setContentsMargins(24, 20, 24, 20);
	rows->setSpacing(12);

	auto* top = new QHBoxLayout;
	auto* mark = new Wordmark(this);
	auto* version = new QLabel(u8"バージョン" MOJICHAN_VERSION, this);
	version->setObjectName("detail");
	version->setTextInteractionFlags(Qt::TextSelectableByMouse);
	top->addWidget(mark);
	top->addWidget(version, 1, Qt::AlignVCenter | Qt::AlignRight);
	rows->addLayout(top);

	auto* state = new Notice(this);
	state->setObjectName("updateState");
	state->setMinimumHeight(28);
	auto* action = new Button(this);
	action->setObjectName("updateAction");
	action->setAutoDefault(false);
	auto* line = new QHBoxLayout;
	line->addWidget(state, 1);
	line->addWidget(action);
	rows->addLayout(line);

	auto* automatic = new Check(u8"起動時に更新を確認する", this);
	automatic->setObjectName("updateCheck");
	automatic->setChecked(Updates::automatic(settings));
	connect(automatic, &QCheckBox::toggled, this, [&settings](bool on) { settings.setValue("Check updates", on); });
	rows->addWidget(automatic);
	auto* note = new QLabel(u8"確認するときは、GitHubに最新の版の番号だけを問い合わせます。ゲームの名前や文章は送りません。", this);
	note->setObjectName("detail");
	note->setWordWrap(true);
	rows->addWidget(note);

	auto* text = new QLabel(credits.toHtmlEscaped().replace('\n', "<br>").replace(QRegularExpression("(https://[^\\s<]+)"), "<a href=\"\\1\">\\1</a>"), this);
	text->setWordWrap(true);
	text->setOpenExternalLinks(true);
	text->setTextInteractionFlags(Qt::TextBrowserInteraction);
	rows->addSpacing(6);
	rows->addWidget(text);

	auto* bottom = new QHBoxLayout;
	auto* page = new Button(u8"GitHubのページを開く", this);
	auto* close = new Button(u8"閉じる", this);
	page->setAutoDefault(false);
	close->setAutoDefault(false);
	connect(page, &QPushButton::clicked, this, [] { QDesktopServices::openUrl(QUrl(Updates::home)); });
	connect(close, &QPushButton::clicked, this, &QDialog::accept);
	bottom->addWidget(page);
	bottom->addStretch();
	bottom->addWidget(close);
	rows->addLayout(bottom);

	const auto show = [state, action] {
		const auto& latest = Updates::latest();
		const bool available = latest.state == Updates::State::Available;
		state->say(Updates::describe(latest), available || latest.state == Updates::State::Current ? Notice::Done
			: latest.state == Updates::State::Failed ? Notice::Alarm : Notice::Plain);
		action->setText(available ? u8"配布ページを開く" : u8"更新を確認");
		action->setPrimary(available);
		action->setEnabled(latest.state != Updates::State::Checking);
	};
	connect(action, &QPushButton::clicked, this, [] {
		const auto& latest = Updates::latest();
		if (latest.state == Updates::State::Available) QDesktopServices::openUrl(QUrl(latest.page));
		else Updates::check();
	});
	Updates::watch(this, show);
	show();
	setFixedWidth(600);
	QTimer::singleShot(0, this, [mark] { mark->play(); });
}
