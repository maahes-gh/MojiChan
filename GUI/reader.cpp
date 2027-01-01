#include "reader.h"
#include "theme.h"

#include <QApplication>
#include <QDateTime>
#include <QFileDialog>
#include <QFormLayout>
#include <QSpinBox>
#include <QDir>
#include <QUrl>
#include <QFileInfo>
#include <QMessageBox>
#include <QSaveFile>
#include <QTimer>
#include <QScrollBar>
#include <QListView>
#include <QStandardItemModel>
#include <QSettings>
#include <QTextDocument>
#include <utility>

namespace
{
	constexpr int MinimumFontSize = 8, MaximumFontSize = 48;
}

void Reader::setup(QMainWindow* window, QSettings& settings)
{
	preferences = &settings;
	setupUi(window);
	readerLayout->setContentsMargins(22, 20, 22, 18);
	readerLayout->setSpacing(14);
	gameBar->setSpacing(10);
	readerBar->setSpacing(10);
	sourceBar->setSpacing(10);
	for (auto combo : { processCombo, ttCombo })
	{
		combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
		combo->setMinimumContentsLength(4);
	}
	textOutput->document()->setDocumentMargin(20);
	statusLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	QFont font("Yu Gothic UI", 15);
	font.fromString(settings.value("Font", font.toString()).toString());
	setReadingFont(font);
	applyTheme(darkMode());
	centralWidget->alignControls();
	centralWidget->setFocus();
	autoCopyBox->setChecked(settings.value("Auto copy game text", false).toBool());
	QObject::connect(autoCopyBox, &QCheckBox::toggled, window, [this](bool enabled) {
		preferences->setValue("Auto copy game text", enabled);
	});
	QObject::connect(textOutput, &QPlainTextEdit::textChanged, window, [this] { updateActions(); });
	auto gameChanged = [this](int index) {
		detachButton->setEnabled(index >= 0);
		processCombo->setToolTip(processCombo->itemData(index, Qt::ToolTipRole).toString());
		// 選ぶ前だけ金色で目立たせ、読んでいる間はほかのボタンと同じ見た目にします。
		attachButton->setPrimary(index < 0);
		textOutput->setHint(index < 0 ? u8"上の「ゲームを選択」を押して、起動中のゲームを選んでください。"
			: u8"ゲームの文章を進めてください。本文が届くと、自動で表示します。");
	};
	processCombo->showNameOnly(u8"ゲームは未選択です");
	QObject::connect(processCombo, qOverload<int>(&QComboBox::currentIndexChanged), window, gameChanged);
	gameChanged(processCombo->currentIndex());
	ttCombo->setView(new QListView(ttCombo));
	ttCombo->showMarks();
	recommendButton->setEnabled(false);
	showAllButton->setEnabled(false);
	previewTimer = new QTimer(window);
	previewTimer->setSingleShot(true);
	previewTimer->setInterval(350);
	QObject::connect(previewTimer, &QTimer::timeout, window, [this] { refreshSources(); });
	tidyTimer = new QTimer(window);
	tidyTimer->setSingleShot(true);
	tidyTimer->setInterval(50);
	QObject::connect(tidyTimer, &QTimer::timeout, window, [this] { updateSources(); });
	logTimer = new QTimer(window);
	logTimer->setSingleShot(true);
	logTimer->setInterval(1000);
	QObject::connect(logTimer, &QTimer::timeout, window, [this] { flushLog(); });
	QObject::connect(showAllButton, &QPushButton::toggled, window, [this] { updateSources(); });
	QObject::connect(processCombo, qOverload<int>(&QComboBox::currentIndexChanged), window,
		[this] { refreshSources(true); });
	setGameSource(false);
	saveButton->setShortcut(QKeySequence::Save);
	QObject::connect(saveButton, &QPushButton::clicked, window, [this, window] {
		// 保存先を選ぶ間にも受信するため、押した時点で表示中の内容を保持します。
		const auto snapshot = textOutput->toPlainText();
		if (!canExport || snapshot.isEmpty()) return;
		const auto name = QDateTime::currentDateTime().toString("'MojiChan-'yyyyMMdd-HHmmss'.txt'");
		const auto path = QFileDialog::getSaveFileName(window, u8"履歴を保存", name, u8"テキストファイル (*.txt)");
		if (path.isEmpty()) return;
		const auto error = saveUtf8(path, snapshot);
		if (!error.isEmpty())
			QMessageBox::warning(window, u8"保存できませんでした", u8"保存先と空き容量を確認してください。\n" + error);
		else statusLabel->say(u8"保存しました", Notice::Done);
	});
}

void Reader::syncSettings()
{
	preferences->sync();
}

QString Reader::saveUtf8(const QString& path, const QString& text)
{
	QSaveFile file(path);
	if (!file.open(QIODevice::WriteOnly)) return file.errorString();
	const auto bytes = text.toUtf8();
	if (file.write(bytes) != bytes.size() || !file.commit()) return file.errorString();
	return {};
}

void Reader::setReadingFont(QFont font)
{
	font.setPointSize(qBound(MinimumFontSize, font.pointSize() > 0 ? font.pointSize() : 15, MaximumFontSize));
	textOutput->setFont(font);
	preferences->setValue("Font", font.toString());
}

bool Reader::darkMode() const
{
	return preferences->value("Dark mode", true).toBool();
}

void Reader::setDarkMode(bool dark)
{
	applyTheme(dark);
	preferences->setValue("Dark mode", dark);
}

void Reader::addDisplaySettings(QDialog* dialog, QFormLayout* layout)
{
	auto* darkBox = new Check(u8"ダークモード", dialog);
	darkBox->setObjectName("darkBox");
	darkBox->setChecked(darkMode());
	layout->addRow(darkBox);
	darkBox->setFocus(); // 開いた直後にキーを押しても、保存ボタンが反応しないようにします。
	auto* sizeBox = new Number(dialog);
	sizeBox->setObjectName("fontSizeBox");
	sizeBox->setRange(MinimumFontSize, MaximumFontSize);
	sizeBox->setSuffix(" pt");
	sizeBox->setValue(textOutput->font().pointSize());
	layout->addRow(u8"文字サイズ", sizeBox);
	// 切り替えた欄を中心に、新しい配色が円の形で広がります。
	const auto change = [this, darkBox](const QList<QWidget*>& windows, bool dark) {
		Scene::reveal(windows, darkBox->mapToGlobal(QPoint(10, darkBox->height() / 2)), [&] { setDarkMode(dark); });
	};
	QObject::connect(darkBox, &QCheckBox::toggled, dialog, [this, dialog, change](bool dark) { change({ centralWidget->window(), dialog }, dark); });
	QObject::connect(sizeBox, qOverload<int>(&QSpinBox::valueChanged), dialog, [this](int size) {
		QFont font = textOutput->font();
		font.setPointSize(size);
		setReadingFont(font);
	});
	QObject::connect(dialog, &QDialog::rejected, dialog, [this, change, dark = darkMode(), font = textOutput->font()] {
		if (darkMode() != dark) change({ centralWidget->window() }, dark);
		if (textOutput->font() != font) setReadingFont(font);
	});
}

void Reader::setGameSource(bool game)
{
	canExport = game;
	updateActions();
}

void Reader::showHistory(const QString& text, quint64 sequence)
{
	displayedSequence = sequence;
	// 抽出元を選ぶ前に届いていた文も、次の文が届いたときに一緒に記録します。
	const int index = ttCombo->currentIndex();
	const bool game = index >= 0 && index < samples.size() && samples.at(index).process;
	const auto position = game ? recorded.value(samples.at(index).id) : sequence;
	unrecorded = text.right(int(qMin<quint64>(sequence > position ? sequence - position : 0, text.size())));
	textOutput->setPlainText(text);
	textOutput->moveCursor(QTextCursor::End);
	textOutput->settle();
}

bool Reader::appendSentence(qint64 id, const QString& text, quint64 sequence)
{
	const int index = ttCombo->currentIndex();
	if (index < 0 || index >= samples.size() || text.isEmpty()) return false;
	const auto& sample = samples.at(index);
	// 受信後にゲームや抽出元が変わっていたら、画面とクリップボードは更新しません。
	if (sample.id != id || (sample.process && sample.process != processCombo->currentData().toUInt())) return false;
	if (sequence <= displayedSequence) return false;
	displayedSequence = sequence;
	const bool copy = sample.process && autoCopyBox->isChecked();
	auto* scroll = textOutput->verticalScrollBar();
	const bool atBottom = scroll->maximum() - scroll->value() <= 3;
	QTextCursor cursor(textOutput->document());
	cursor.movePosition(QTextCursor::End);
	const auto line = text.endsWith('\n') ? text : text + '\n';
	cursor.insertText(line);
	textOutput->arrived(line.size());
	if (atBottom) scroll->setValue(scroll->maximum());
	if (sample.process) unrecorded += line;
	recordShown();
	return copy;
}

void Reader::recordShown()
{
	const auto text = std::exchange(unrecorded, QString());
	const int index = ttCombo->currentIndex();
	if (text.isEmpty() || index < 0 || index >= samples.size()) return;
	const auto& sample = samples.at(index);
	const auto game = games.find(sample.process);
	if (game == games.end() || game->log.isEmpty()) return;
	recorded[sample.id] = displayedSequence;
	if (!keepsLog()) return;
	if (!game->dated) gameLog.add(game->log, QDateTime::currentDateTime().toString(u8"【yyyy/MM/dd HH:mm】\n"));
	game->dated = true;
	gameLog.add(game->log, text);
	if (!logTimer->isActive()) logTimer->start();
}

void Reader::flushLog()
{
	const auto previous = std::exchange(logError, gameLog.flush());
	statusLabel->setToolTip(logError);
	if (logError != previous) updateActions();
	// 書けなかった分は、ファイルが使えるようになるまで試し続けます。
	if (!logError.isEmpty()) logTimer->start();
}

QString Reader::logFolder() const
{
	return QFileInfo(preferences->fileName()).absoluteDir().filePath("History");
}

bool Reader::keepsLog() const
{
	// もう一方の版の画面で変えた設定も反映します。
	preferences->sync();
	return preferences->value("Save history", true).toBool();
}

void Reader::setKeepsLog(bool keep)
{
	preferences->setValue("Save history", keep);
	preferences->sync();
}

void Reader::updateActions()
{
	saveButton->setEnabled(canExport && !textOutput->document()->isEmpty());
	statusLabel->say(logError.isEmpty() ? QString() : QString(u8"履歴を自動保存できません"), Notice::Alarm);
}

namespace
{
	// 「|呼び出し元:分類:コード」のうち、呼び出し元の上位の桁はゲームの起動ごとに変わります。
	// 変わらない下位16ビットだけを残し、前回と同じ抽出元を見分けます。
	QString stableIdentity(const QString& identity)
	{
		if (!identity.startsWith('|')) return identity;
		const int end = identity.indexOf(':');
		bool valid = false;
		const auto context = identity.mid(1, end - 1).toULongLong(&valid);
		return valid ? QString("|%1").arg(context & 0xffff) + identity.mid(end) : identity;
	}
}

void Reader::addSource(qint64 id, quint32 process, const QString& label, const QString& key, const QString& details, const QString& identity)
{
	samples.append(Moji::Sample{ id, process, {} });
	identities.append(stableIdentity(identity));
	ranking.resize(samples.size());
	ttCombo->addItem(label, key);
	ttCombo->setItemData(samples.size() - 1, details, Qt::ToolTipRole);
	if (process && process != processCombo->currentData().toUInt()) setSourceVisible(samples.size() - 1, false);
}

void Reader::removeSource(int index)
{
	if (index < 0 || index >= samples.size()) return;
	const auto& source = samples.at(index);
	auto game = games.find(source.process);
	if (game != games.end() && game->manualId == source.id) game->manualId = -1;
	if (game != games.end() && game->autoId == source.id) game->autoId = -1;
	recorded.remove(source.id);
	samples.removeAt(index);
	identities.removeAt(index);
	ranking.removeAt(index);
	suggested = suggested == index ? -1 : suggested - (suggested > index);
	ttCombo->removeItem(index);
	// 切断中は残りの抽出元も続けて消えるので、判定のやり直しは最後に1度だけにします。
	tidyTimer->start();
}

void Reader::queuePreview(qint64 id, QString text)
{
	text.truncate(160);
	if (!text.isEmpty() && text.at(text.size() - 1).isHighSurrogate()) text.chop(1);
	if (text.trimmed().isEmpty()) return;
	// 受信側で保持するのは、判定に使う直近の数件の先頭だけです。
	QMutexLocker lock(&previewLock);
	if (pending.isEmpty()) QMetaObject::invokeMethod(previewTimer, "start", Qt::QueuedConnection);
	auto& waiting = pending[id];
	waiting.append(std::move(text));
	if (waiting.size() > Moji::Sample::LIMIT) waiting.removeFirst();
}

namespace
{
	QString gameKey(const QString& path)
	{
		if (path.isEmpty() || path == "???") return {};
		const QString normalized = QDir::cleanPath(QDir::fromNativeSeparators(path)).toCaseFolded();
		return "Games/" + QString::fromLatin1(QUrl::toPercentEncoding(normalized)) + "/Source";
	}

	// 手動で選んでいなくても、一度読んだゲームだと分かるようにする印
	QString readKey(QString key) { return key.replace(key.lastIndexOf('/') + 1, 6, "Read"); }
}

void Reader::setSourceVisible(int index, bool visible)
{
	auto* list = static_cast<QListView*>(ttCombo->view());
	auto* model = static_cast<QStandardItemModel*>(ttCombo->model());
	if (list->isRowHidden(index) == visible) list->setRowHidden(index, !visible);
	if (model->item(index)->isEnabled() != visible) model->item(index)->setEnabled(visible);
}

void Reader::refreshSources(bool force)
{
	{
		QMutexLocker lock(&previewLock);
		if (!force && pending.isEmpty()) return;
	}
	updateSources();
	const int target = automaticSource();
	if (target < 0 || !showSource) return;
	auto& game = games[samples.at(target).process];
	game.autoId = samples.at(target).id;
	if (!game.key.isEmpty()) preferences->setValue(readKey(game.key), true);
	showSource(target);
}

void Reader::updateSources()
{
	QHash<qint64, QStringList> incoming;
	{
		QMutexLocker lock(&previewLock);
		incoming.swap(pending);
	}
	if (!incoming.isEmpty()) ++turn;
	for (auto& sample : samples)
	{
		const auto it = incoming.constFind(sample.id);
		if (it == incoming.cend()) continue;
		for (const auto& text : *it) sample.add(text, turn);
	}
	ranking = Moji::assess(samples);
	const auto process = processCombo->currentData().toUInt();
	int hidden = 0, sources = 0;
	suggested = steadySuggestion();
	for (int i = 0; i < samples.size(); ++i)
	{
		const auto& sample = samples.at(i);
		if (!sample.process) continue;
		const auto& result = ranking.at(i);
		if (sample.process != process)
		{
			setSourceVisible(i, false);
			continue;
		}
		++sources;
		const bool optional = result.hide && i != ttCombo->currentIndex();
		if (optional) ++hidden;
		setSourceVisible(i, !optional || showAllButton->isChecked());
		const auto latest = sample.latest().text;
		if (latest.isEmpty()) continue;
		QString type;
		switch (result.kind)
		{
		case Moji::Kind::Body:
			type = i == suggested ? result.repeated ? u8"おすすめ(繰り返しあり)" : u8"おすすめ" : result.repeated ? u8"繰り返しの疑い" : u8"本文";
			break;
		case Moji::Kind::Name: type = u8"名前候補"; break;
		case Moji::Kind::Menu: type = u8"メニュー"; break;
		case Moji::Kind::Broken: type = u8"文字化けの疑い"; break;
		default: type = u8"候補"; break;
		}
		if (result.duplicate) type = u8"重複候補";
		ttCombo->setItemData(i, i == suggested ? ReaderComboBox::Suggested : result.duplicate ? ReaderComboBox::Other
			: result.kind == Moji::Kind::Body ? ReaderComboBox::Body : result.kind == Moji::Kind::Name ? ReaderComboBox::Name : ReaderComboBox::Other,
			ReaderComboBox::Mark);
		auto preview = latest.left(48);
		if (!preview.isEmpty() && preview.at(preview.size() - 1).isHighSurrogate()) preview.chop(1);
		const auto label = QString(u8"%1 %2　%3").arg(type).arg(sample.id).arg(preview);
		if (label != ttCombo->itemText(i)) ttCombo->setItemText(i, label);
		// 閉じている欄には見本を出しません。本文と同じ文が1文ごとに書き換わるのを防ぎます。
		ttCombo->setItemData(i, QString("%1 %2").arg(i == suggested ? QString(u8"おすすめ") : type).arg(sample.id), ReaderComboBox::ShortText);
	}
	// 隠した数は受信中に増減するので、ボタンの文字や色には出しません。
	showAllButton->setEnabled(sources > 0);
	showAllButton->setToolTip(QString(u8"重複や文字化けで隠した抽出元も一覧に出します(今は%1件)。もう一度押すと隠します。").arg(hidden));
	const bool canRecommend = suggested >= 0 && suggested != ttCombo->currentIndex();
	// 押した後に無効になると、枠が隣の「すべて表示」に移って紛らわしいため、選んだ抽出元の欄に移します。
	if (!canRecommend && recommendButton->hasFocus()) ttCombo->setFocus();
	recommendButton->setEnabled(canRecommend);
}

// おすすめを返します。候補の点数は1文ごとに入れ替わるので、はっきりした理由があるときだけ前回から変えます。
int Reader::steadySuggestion()
{
	const auto process = processCombo->currentData().toUInt();
	const auto game = games.find(process);
	int best = -1, previous = -1;
	for (int i = 0; i < samples.size(); ++i)
	{
		if (!samples.at(i).process || samples.at(i).process != process) continue;
		if (ranking.at(i).recommended) best = i;
		if (game != games.end() && samples.at(i).id == game->suggestedId) previous = i;
	}
	if (game == games.end()) return best;
	int choice = best;
	if (previous >= 0 && best != previous && !(best < 0 && ranking.at(previous).garbled))
	{
		choice = previous;
		if (best >= 0)
		{
			// 大きな点差が続いたときは、最初の見立てが外れていたと考えて一度だけ変えます。
			const bool ahead = ranking.at(best).score >= ranking.at(previous).score + 10;
			if (!ahead || game->leaderId != samples.at(best).id) game->lead = 0;
			game->leaderId = samples.at(best).id;
			if (ahead && samples.at(best).latest().turn > game->leadTurn) ++game->lead;
			game->leadTurn = turn;
			if (betterSource(previous, best) || game->lead >= 10) choice = best;
		}
	}
	if (choice == best) game->lead = 0;
	// 止まった抽出元の点数は下がらないので、順位に関係なく、文が届き続けている本文の候補を探します。
	int moving = -1;
	for (int i = 0; previous >= 0 && choice == previous && i < samples.size(); ++i)
	{
		const auto& result = ranking.at(i);
		if (samples.at(i).process != process || result.kind != Moji::Kind::Body || result.hide || result.repeated) continue;
		if (Moji::overtaken(samples.at(previous), samples.at(i)) && (moving < 0 || result.score > ranking.at(moving).score)) moving = i;
	}
	if (moving >= 0) choice = moving;
	game->suggestedId = choice >= 0 ? samples.at(choice).id : -1;
	return choice;
}

// 今の抽出元に文字化けか繰り返しが見つかったか、まだ数文しか届いていないときに、代わりの方がよいと判断します。
bool Reader::betterSource(int current, int other) const
{
	const auto flawed = [&](int i) { return ranking.at(i).garbled || ranking.at(i).repeated; };
	return (flawed(current) && !flawed(other)) || (samples.at(current).recent.size() < 3 && samples.at(other).recent.size() >= 3);
}

// 自動で切り替える先を返します。切り替えないときは-1です。手動で選んだ後は何もしません。
int Reader::automaticSource() const
{
	const auto process = processCombo->currentData().toUInt();
	const auto game = games.constFind(process);
	const int current = ttCombo->currentIndex();
	if (suggested < 0 || suggested == current || game == games.cend() || game->manualId >= 0) return -1;
	if (ttCombo->view()->isVisible()) return -1; // 一覧から選んでいる途中です。
	const auto& shown = samples.at(current);
	// 初回は動作ログから切り替えます。その後に利用者が動作ログを開いたときは戻しません。
	if (game->autoId < 0) return shown.process == process ? -1 : suggested;
	if (shown.id != game->autoId) return -1;
	return betterSource(current, suggested) ? suggested : -1;
}

bool Reader::sameGame(const QString& a, const QString& b)
{
	return !gameKey(a).isEmpty() && gameKey(a) == gameKey(b);
}

void Reader::openGame(quint32 process, const QString& path, const QString& previous)
{
	const auto key = gameKey(path);
	games.insert(process, Game{ key,
		key.isEmpty() ? QString() : stableIdentity(preferences->value(key, previous).toString()),
		key.isEmpty() ? QString() : GameLog::fileFor(logFolder(), path) });
}

void Reader::showGame(quint32 process, const QString& name, const QString& details)
{
	processCombo->addItem(name, process);
	const int index = processCombo->count() - 1;
	processCombo->setItemData(index, details, Qt::ToolTipRole);
	if (index == processCombo->currentIndex()) processCombo->setToolTip(details);
}

bool Reader::knowsGame(const QString& path) const
{
	const auto key = gameKey(path);
	return !key.isEmpty() && (preferences->contains(key) || preferences->contains(readKey(key)));
}

void Reader::closeGame(quint32 process)
{
	games.remove(process);
}

void Reader::forgetGame(const QString& path)
{
	const auto key = gameKey(path);
	if (key.isEmpty()) return;
	preferences->remove(key);
	preferences->remove(readKey(key));
	for (auto& game : games) if (game.key == key) game.choice.clear();
}

void Reader::remember(int index)
{
	if (index < 0 || index >= samples.size()) return;
	const auto process = samples.at(index).process;
	auto it = games.find(process ? process : processCombo->currentData().toUInt());
	if (it == games.end()) return;
	it->manualId = samples.at(index).id;
	if (!process || it->key.isEmpty()) return;
	const auto& identity = identities.at(index);
	if (identity.isEmpty()) return;
	it->choice = identity;
	preferences->setValue(it->key, identity);
}

int Reader::sourceForGame() const
{
	const auto process = processCombo->currentData().toUInt();
	const auto manual = games.value(process).manualId;
	const auto automatic = manual < 0 ? games.value(process).autoId : -1;
	int fallback = -1;
	for (int i = 0; i < samples.size(); ++i)
	{
		const auto& sample = samples.at(i);
		if (!sample.process && fallback < 0) fallback = i;
		if (sample.process == process && sample.id == manual) return i;
		if (sample.process == process && sample.id == automatic) fallback = i;
	}
	const int restored = restoredSource();
	return restored >= 0 ? restored : fallback;
}

int Reader::restoredSource() const
{
	const auto process = processCombo->currentData().toUInt();
	const auto it = games.constFind(process);
	if (it == games.cend() || it->manualId >= 0 || it->choice.isEmpty()) return -1;
	int match = -1;
	for (int i = 0; i < samples.size(); ++i)
	{
		if (samples.at(i).process != process || identities.at(i) != it->choice) continue;
		if (match >= 0) return -1;
		match = i;
	}
	return match;
}

void Reader::applyTheme(bool dark)
{
	const QFont reading = textOutput->font();
	setTheme(dark);
	// 配色を設定し直すと、本文と案内文の文字が起動時のものに戻るため、変更前の文字を設定し直します。
	textOutput->setFont(reading);
	textOutput->viewport()->setFont(reading);
	for (auto* window : QApplication::topLevelWidgets()) if (window->isVisible() && window->windowType() != Qt::Popup) Scene::paintTitleBar(window);
	centralWidget->update();
}
