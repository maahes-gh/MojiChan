#include "reader.h"
#include "japanese.h"
#include "edition.h"
#include "gametarget.h"
#include "attachprocessdialog.h"
#include "about.h"
#include "theme.h"
#include "updates.h"
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QSpinBox>
#include <QStyle>
#include <QPainter>
#include <QImage>
#include <QMenu>
#include <QApplication>
#include <QFile>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFontDatabase>
#include <QTextBlock>
#include <QTextLayout>
#include <QTimer>
#include <thread>
#include <QListView>
#include <QSettings>
#include <QTemporaryDir>
#include <cstdio>
#include <qt_windows.h>

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return 1; } } while (false)

int main(int argc, char** argv)
{
	QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
	QApplication app(argc, argv);
	app.setStyle("Fusion");
	app.setProperty("still", true); // 動きの途中ではなく、結果だけを確かめます。
	QTranslator japanese;
	CHECK(InstallJapaneseUi(japanese));
	QDialogButtonBox buttons(QDialogButtonBox::Cancel);
	CHECK(buttons.button(QDialogButtonBox::Cancel)->text().contains(u8"キャンセル"));
	// 画面を出さない環境にはフォントがなく、文字が描かれないため、Windowsのものを読み込みます。
	if (app.platformName() == "offscreen")
		for (const auto* file : { "YuGothR.ttc", "YuGothB.ttc" }) QFontDatabase::addApplicationFont(qEnvironmentVariable("SystemRoot") + "/Fonts/" + file);
	app.setFont(QFont("Yu Gothic UI", 11));
	const int bundleArg = app.arguments().indexOf("--bundle-root");
	if (bundleArg > 0)
	{
		CHECK(bundleArg + 1 < app.arguments().size());
		const QDir root(app.arguments().at(bundleArg + 1));
		const auto primary = Edition::locate(root.absolutePath(), false);
		const auto other = Edition::locate(root.absoluteFilePath("runtime/x64"), true);
		CHECK(primary.companion == root.absoluteFilePath("runtime/x64/MojiChan.exe"));
		CHECK(other.companion == root.absoluteFilePath("MojiChan.exe"));
		CHECK(primary.preferences == other.preferences);
	}
	QTemporaryDir dir;
	CHECK(dir.isValid());
	const auto ini = dir.filePath("test.ini");
	const auto out = dir.filePath("sample.txt");
	{
		const auto secondary = dir.filePath("runtime/x64");
		CHECK(QDir().mkpath(secondary));
		CHECK(Edition::locate(secondary, true).preferences == secondary + "/MojiChan.ini");
		CHECK(Reader::saveUtf8(dir.filePath("MojiChan.bundle"), "MojiChan-GUI-1\n").isEmpty());
		CHECK(Edition::locate(dir.path(), false).companion.isEmpty());
		// 空ファイルで配置だけを照合します。別のアプリは起動しません。
		CHECK(Reader::saveUtf8(dir.filePath("MojiChan.exe"), {}).isEmpty());
		CHECK(Reader::saveUtf8(secondary + "/MojiChan.exe", {}).isEmpty());
		const auto primary = Edition::locate(dir.path(), false);
		CHECK(Reader::saveUtf8(dir.filePath("MojiChan.bundle"), "MojiChan-GUI-1\r\n").isEmpty());
		const auto other = Edition::locate(secondary, true);
		CHECK(primary.companion == secondary + "/MojiChan.exe");
		CHECK(other.companion == dir.filePath("MojiChan.exe"));
		CHECK(primary.preferences == other.preferences);
		CHECK(Edition::locate(dir.path(), true).companion.isEmpty());
		CHECK(Reader::saveUtf8(dir.filePath("MojiChan.bundle"), "other").isEmpty());
		CHECK(Edition::locate(dir.path(), false).companion.isEmpty());

		const bool is64 = sizeof(void*) == 8;
		const auto game = [](DWORD id, const char* exe, const char* title, bool x64, bool known = false) {
			ProcessInfo info;
			info.processId = id;
			info.processName = exe;
			info.windowTitle = title;
			info.is64Bit = x64;
			info.known = known;
			return info;
		};
		std::vector<ProcessInfo> games{ game(42, "stars.exe", u8"星あかり", is64), game(73, "dawn.exe", u8"夜明け", !is64),
			game(90, "helper.exe", "", is64) };
		AttachProcessDialog dialog(nullptr, games, [&games] { return games; });
		auto* input = dialog.findChild<QLineEdit*>("processEdit");
		auto* list = dialog.findChild<QListView*>("processList");
		auto* windowOnly = dialog.findChild<QCheckBox*>("filterNoTitleCheckbox");
		QPushButton* action = nullptr;
		for (auto* button : dialog.findChildren<QPushButton*>()) if (button->isDefault()) action = button;
		CHECK(input && action && !action->isEnabled() && action->text() == u8"決定");
		CHECK(!dialog.findChild<QPushButton*>("refreshButton"));
		// ウィンドウのないものは最初から隠し、外せば表示します。
		CHECK(windowOnly->isChecked() && list->isRowHidden(2) && !list->isRowHidden(1));
		windowOnly->click();
		CHECK(!list->isRowHidden(2));
		windowOnly->click();
		// 行を選んでも、入力欄と一覧の絞り込みは変わりません。
		list->setCurrentIndex(list->model()->index(0, 0));
		CHECK(dialog.SelectedProcessId() == 42 && action->isEnabled() && input->text().isEmpty() && !list->isRowHidden(1));
		// 名前で1件に絞れたら、そのまま決定できます。
		input->setText(u8"夜明け");
		CHECK(dialog.SelectedProcessId() == 73 && list->isRowHidden(0));
		CHECK(dialog.needsOtherEdition() && action->text() == u8"対応版を開く");
		input->setText(u8"なし");
		CHECK(dialog.SelectedProcessId() == 0 && !action->isEnabled());
		input->clear();
		// 開いている間に起動したゲームは自動で加わり、選択は変わりません。終了したゲームは消えます。
		const auto wait = [](int ms) {
			QEventLoop loop;
			QTimer::singleShot(ms, &loop, &QEventLoop::quit);
			loop.exec();
		};
		list->setCurrentIndex(list->model()->index(0, 0));
		games.insert(games.begin(), game(55, "rain.exe", u8"雨の駅", is64));
		games[1].windowTitle = u8"星あかり 第2章";
		wait(1700);
		CHECK(list->model()->rowCount() == 4 && dialog.SelectedProcessId() == 42);
		CHECK(list->currentIndex().data().toString() == u8"星あかり 第2章");
		games.erase(games.begin() + 1);
		wait(1700);
		CHECK(list->model()->rowCount() == 3 && dialog.SelectedProcessId() == 0 && !action->isEnabled());
		games.push_back(game(42, "stars.exe", "", is64));
		wait(1700);
		// 引き継いだ候補は、ウィンドウがなくても表示します。
		dialog.reviewSelection(42);
		CHECK(dialog.SelectedProcessId() == 42 && !dialog.needsOtherEdition() && !list->isRowHidden(list->currentIndex().row()));
		CHECK(action->isEnabled() && action->text() == u8"決定");
		CHECK(dialog.result() != QDialog::Accepted);
		dialog.reviewSelection(73);
		CHECK(!action->isEnabled());
		dialog.reviewSelection(999);
		CHECK(!action->isEnabled() && dialog.SelectedProcessId() == 0);
		input->setText("face");
		CHECK(!action->isEnabled());
		input->setText("0x2a");
		CHECK(dialog.SelectedProcessId() == 42);
		input->setText("4242");
		CHECK(dialog.SelectedProcessId() == 4242 && action->isEnabled());
		// 前に読んだゲームが起動していれば、選んだ状態で開きます。
		AttachProcessDialog again(nullptr, { game(7, "a.exe", u8"前のゲーム", is64, true), game(8, "b.exe", u8"別のゲーム", is64) });
		CHECK(again.SelectedProcessId() == 7);
	}
	{
		CHECK(!ProcessList::isGameRenderer("C:\\Program Files\\WindowsApps\\Chat\\app\\Chat.exe"));
		CHECK(!ProcessList::isGameRenderer("C:\\Users\\a\\AppData\\Local\\App\\App.exe"));
		CHECK(ProcessList::isGameRenderer("C:\\Program Files (x86)\\Steam\\steamapps\\common\\Game\\Game.exe"));
		CHECK(ProcessList::isGameRenderer("D:\\Games\\Game\\Game.exe"));
		// 実際のPCで、一覧を作る時間だけを測ります。名前は表示も保存もしません。
		ProcessList processes(false, [](const QString&) { return false; });
		QElapsedTimer timer;
		timer.start();
		const auto count = processes.read().size();
		const auto first = timer.restart();
		CHECK(processes.read().size() + 20 > count);
		std::printf("Process list: %d, first %lld ms, next %lld ms\n", int(count), first, timer.elapsed());
	}
	{
		QSettings settings(ini, QSettings::IniFormat);
		QMainWindow window;
		Reader reader;
		reader.setup(&window, settings);
		{
			// 文字が切れない幅を取ります。
			auto* button = reader.showAllButton;
			CHECK(QApplication::platformName() != "windows" || button->width() - 30 >= button->fontMetrics().horizontalAdvance(button->text()));
		}
		window.setAttribute(Qt::WA_DontShowOnScreen);
		window.show();
		app.processEvents();
		CHECK(!reader.autoCopyBox->isChecked() && reader.darkMode());
		CHECK(!reader.detachButton->isEnabled() && !reader.saveButton->isEnabled());
		CHECK(reader.textOutput->isReadOnly());
		{
			// 案内文は本文欄の中の描画領域に出るので、その文字サイズも本文と同じになるかを見ます。
			const auto hintSize = [&] { app.processEvents(); return reader.textOutput->viewport()->font().pointSize(); };
			CHECK(hintSize() == 15);
			// 設定画面の変更はすぐ画面に映り、保存せずに閉じると元に戻ります。
			QDialog dialog(&window);
			QFormLayout layout(&dialog);
			reader.addDisplaySettings(&dialog, &layout);
			auto* dark = dialog.findChild<QCheckBox*>("darkBox");
			auto* size = dialog.findChild<QSpinBox*>("fontSizeBox");
			CHECK(dark->isChecked() && size->value() == 15 && size->minimum() == 8 && size->maximum() == 48);
			size->setValue(30);
			CHECK(reader.textOutput->font().pointSize() == 30 && hintSize() == 30);
			dark->click();
			// 配色を切り替えても、文字サイズは変わりません。
			CHECK(!reader.darkMode() && !theme().dark);
			CHECK(reader.textOutput->font().pointSize() == 30 && hintSize() == 30);
			dialog.reject();
			CHECK(reader.darkMode() && theme().dark);
			CHECK(reader.textOutput->font().pointSize() == 15 && hintSize() == 15);
			size->setValue(16);
			dialog.accept();
			CHECK(reader.textOutput->font().pointSize() == 16 && hintSize() == 16);
			CHECK(!reader.centralWidget->findChild<QCheckBox*>("darkBox"));
		}
		std::printf("Minimum width: %d\n", window.minimumSizeHint().width());
		CHECK(window.minimumSizeHint().width() <= 720);
		reader.addSource(0, 0, u8"動作ログ", "console", "");
		CHECK(reader.attachButton->text() == u8"ゲームを選択" && reader.attachButton->property("primary").toBool());
		if (app.arguments().contains("--preview")) CHECK(window.grab().save("empty.png"));
		reader.showGame(42, u8"星あかり", u8"C:/A/星あかり.exe");
		// 1つだけのときは名前の表示欄になり、押せません。
		CHECK(!reader.processCombo->isEnabled() && reader.processCombo->toolTip() == u8"C:/A/星あかり.exe");
		CHECK(!reader.attachButton->property("primary").toBool());
		reader.openGame(42, u8"C:/A/星あかり.exe", "saved");
		reader.addSource(1, 42, "A", "a", "", "saved");
		reader.addSource(2, 42, "B", "b", "", "manual");
		reader.addSource(3, 42, "C", "c", "");
		reader.addSource(4, 43, "D", "d", "", "second-game");
		std::thread input([&reader] {
			for (int id : { 1, 2, 4 })
			{
				reader.queuePreview(id, u8"「空を見てごらん。」");
				reader.queuePreview(id, u8"「今夜は、星がよく見えるね。」");
			}
			reader.queuePreview(3, u8"セーブ");
		});
		input.join();
		{
			QEventLoop loop;
			QTimer timeout;
			timeout.setSingleShot(true);
			QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
			QObject::connect(reader.ttCombo->model(), &QAbstractItemModel::dataChanged, &loop, [&] {
				if (reader.ttCombo->itemText(3).contains(u8"メニュー")) loop.quit();
			});
			timeout.start(3000);
			loop.exec();
			CHECK(timeout.isActive());
		}
		CHECK(reader.recommendation() == 1 && reader.ttCombo->currentIndex() == 0);
		auto* list = static_cast<QListView*>(reader.ttCombo->view());
		CHECK(list->isRowHidden(2) && list->isRowHidden(4));
		CHECK(reader.ttCombo->itemText(3).contains(u8"メニュー"));
		CHECK(reader.ttCombo->itemData(2).toString() == "b");
		CHECK(reader.restoredSource() == 1);
		reader.showAllButton->click();
		CHECK(!list->isRowHidden(2) && list->isRowHidden(4));
		CHECK(reader.showAllButton->isChecked() && reader.showAllButton->toolTip().contains(u8"今は1件"));
		if (app.arguments().contains("--preview"))
		{
			QMenu menu;
			reader.advancedButton->setMenu(&menu);
			reader.centralWidget->alignControls();
			app.processEvents();
			CHECK(window.grab().save("toggle.png"));
			reader.advancedButton->setMenu(nullptr);
			reader.centralWidget->alignControls();
		}
		reader.recommendButton->setFocus();
		reader.ttCombo->setCurrentIndex(reader.recommendation());
		reader.refreshSources(true);
		CHECK(!reader.recommendButton->isEnabled() && !reader.showAllButton->hasFocus());
		reader.ttCombo->setCurrentIndex(0);
		reader.refreshSources(true);
		reader.remember(2);
		CHECK(reader.restoredSource() == -1);
		reader.ttCombo->setCurrentIndex(2);
		reader.showAllButton->click();
		CHECK(!list->isRowHidden(2) && reader.ttCombo->currentIndex() == 2);
		reader.queuePreview(2, u8"��壊れた文");
		reader.refreshSources();
		CHECK(!list->isRowHidden(2));
		reader.ttCombo->setCurrentIndex(1);
		reader.queuePreview(2, u8"��別の文");
		reader.refreshSources();
		CHECK(list->isRowHidden(2));
		reader.queuePreview(2, u8"千春");
		reader.refreshSources();
		CHECK(!list->isRowHidden(2) && reader.ttCombo->itemText(2).contains(u8"名前候補"));
		CHECK(reader.ttCombo->currentIndex() == 1);
		reader.removeSource(2);
		CHECK(reader.ttCombo->count() == 4 && reader.recommendation() == 1);
		CHECK(reader.sourceForGame() == 0);
		reader.addSource(6, 42, "B", "b2", "", "manual");
		CHECK(reader.sourceForGame() == 4);
		reader.addSource(7, 42, "B", "b3", "", "manual");
		CHECK(reader.sourceForGame() == 0);
		reader.remember(5);
		CHECK(reader.sourceForGame() == 5);
		reader.removeSource(4);
		CHECK(reader.sourceForGame() == 4);
		reader.removeSource(4);
		CHECK(reader.sourceForGame() == 0);
		CHECK(reader.detachButton->isEnabled());
		reader.textOutput->setPlainText(u8"接続しました");
		CHECK(!reader.saveButton->isEnabled());
		reader.textOutput->clear();
		reader.setGameSource(true);
		CHECK(!reader.saveButton->isEnabled());
		const auto sample = QString::fromUtf8(u8"「今夜は、星がよく見えるね。」\n\n　𠮷野は窓を開けて、夜空を見上げた。🌟\n");
		reader.textOutput->setPlainText(sample);
		CHECK(reader.saveButton->isEnabled());
		CHECK(Reader::saveUtf8(out, "old").isEmpty());
		CHECK(Reader::saveUtf8(out, reader.textOutput->toPlainText()).isEmpty());
		QFile file(out);
		CHECK(file.open(QIODevice::ReadOnly));
		CHECK(file.readAll() == sample.toUtf8());
		file.close();
		CHECK(!Reader::saveUtf8(dir.filePath("missing/a.txt"), sample).isEmpty());
		reader.autoCopyBox->click();
		const auto centerLightness = [&] {
			const auto image = window.grab().toImage();
			return image.pixelColor(image.width() / 2, image.height() / 2).lightness();
		};
		CHECK(theme().dark);
		reader.setDarkMode(!reader.darkMode());
		app.processEvents();
		CHECK(!theme().dark);
		CHECK(centerLightness() > 128);
		CHECK(reader.textOutput->toPlainText() == sample);
		if (app.arguments().contains("--preview")) CHECK(window.grab().save("light.png"));
		reader.setDarkMode(!reader.darkMode());
		app.processEvents();
		CHECK(centerLightness() < 100);
		if (app.arguments().contains("--preview"))
		{
			const auto pixmap = window.grab();
			CHECK(pixmap.save("dark.png"));
			std::printf("Preview: %dx%d, scale %.2f\n", pixmap.width(), pixmap.height(), pixmap.devicePixelRatio());
		}
		reader.remember(1);
		reader.openGame(43, u8"C:/B/星あかり.exe");
		reader.showGame(43, u8"別の星あかり");
		CHECK(reader.processCombo->isEnabled());
		reader.processCombo->setCurrentIndex(1);
		CHECK(!reader.appendSentence(1, "late", 99));
		CHECK(reader.textOutput->toPlainText() == sample);
		CHECK(reader.sourceForGame() == 0);
		CHECK(reader.recommendation() == 3);
		CHECK(list->isRowHidden(1) && !list->isRowHidden(3));
		reader.ttCombo->setCurrentIndex(3);
		reader.remember(3);
		reader.showHistory({}, 0);
		CHECK(!reader.appendSentence(1, "late", 99));
		CHECK(reader.appendSentence(4, "game B", 1));
		CHECK(reader.textOutput->toPlainText() == "game B\n");
		reader.showHistory(u8"はい\n", 7);
		CHECK(!reader.appendSentence(4, u8"はい", 7));
		CHECK(!reader.appendSentence(4, u8"前の文", 6));
		CHECK(reader.appendSentence(4, u8"はい", 8));
		CHECK(reader.textOutput->toPlainText() == u8"はい\nはい\n");
		reader.showHistory({}, 8);
		CHECK(!reader.appendSentence(4, u8"はい", 8));
		CHECK(reader.textOutput->toPlainText().isEmpty());
		reader.processCombo->setCurrentIndex(0);
		CHECK(reader.sourceForGame() == 1);
		reader.ttCombo->setCurrentIndex(1);
		reader.showHistory({}, 0);
		CHECK(!reader.appendSentence(4, "late", 99));
		reader.autoCopyBox->click();
		CHECK(!reader.appendSentence(1, "game A", 1));
		CHECK(reader.textOutput->toPlainText().endsWith("game A\n"));
		reader.autoCopyBox->click();
		reader.ttCombo->setCurrentIndex(0);
		reader.showHistory({}, 0);
		CHECK(!reader.appendSentence(0, "log", 1));
		reader.setDarkMode(!reader.darkMode());
		window.resize(660, 450);
		app.processEvents();
		CHECK(!reader.wordmark->isVisible() && reader.gameLabel->isVisible());
		CHECK(reader.processCombo->x() == reader.ttCombo->x());
		CHECK(reader.settingsButton->geometry().right() == reader.saveButton->geometry().right());
		if (app.arguments().contains("--preview")) CHECK(window.grab().save("narrow.png"));
		window.resize(900, 570);
		app.processEvents();
		CHECK(reader.wordmark->isVisible() && !reader.gameLabel->isVisible());
		CHECK(reader.processCombo->x() == reader.ttCombo->x());
		CHECK(reader.recommendButton->x() == reader.attachButton->x() && reader.recommendButton->geometry().right() == reader.detachButton->geometry().right());
		CHECK(reader.showAllButton->x() == reader.advancedButton->x() && reader.showAllButton->geometry().right() == reader.settingsButton->geometry().right());
		CHECK(reader.saveButton->x() == reader.showAllButton->x() && reader.ttCombo->width() == reader.processCombo->width());
		CHECK(reader.showAllButton->width() >= reader.showAllButton->sizeHint().width() && !reader.showAllButton->isHidden());
		reader.ttCombo->showPopup();
		app.processEvents();
		CHECK(reader.ttCombo->view()->width() > reader.ttCombo->width() + 200);
		reader.ttCombo->hidePopup();
		CHECK(reader.attachButton->x() < reader.detachButton->x() && reader.detachButton->x() < reader.advancedButton->x()
			&& reader.advancedButton->x() < reader.settingsButton->x());
		window.resize(660, 450);
		app.processEvents();
		CHECK(reader.saveButton->geometry().right() < window.width());
		reader.setGameSource(false);
		CHECK(!reader.saveButton->isEnabled());
	}
	{
		// 起動時の指定から、ゲームの番号か名前だけを取り出します。
		const auto targets = GameTarget::fromCommandLine(L"\"C:\\-p\\MojiChan.exe\" --restarted -p42 \"/P星 あかり.exe\" -p");
		CHECK(targets.size() == 3 && targets[0] == L"42" && targets[1] == L"星 あかり.exe" && targets[2].empty());
		CHECK(GameTarget::find(L"42") == std::vector<DWORD>{ 42 } && GameTarget::find(L"0x2a") == std::vector<DWORD>{ 42 });
		CHECK(GameTarget::find(L"").empty() && GameTarget::find(L"起動していないゲーム.exe").empty());
		CHECK(GameTarget::matchesPath(L"C:\\A\\Game.exe", L"game") && GameTarget::matchesPath(L"C:\\A\\Game.exe", L"a\\game.exe"));
		CHECK(!GameTarget::matchesPath(L"C:\\A\\MyGame.exe", L"game.exe"));
	}
	{
		// 動作ログを開いたまま本文が届くと、おすすめに一度だけ切り替えます。
		QSettings settings(dir.filePath("auto.ini"), QSettings::IniFormat);
		QMainWindow window;
		Reader reader;
		reader.setup(&window, settings);
		int moves = 0;
		reader.showSource = [&](int index) {
			++moves;
			reader.ttCombo->setCurrentIndex(index);
			reader.refreshSources(true);
		};
		const auto send = [&](qint64 id, const char* text) {
			reader.queuePreview(id, text);
			reader.refreshSources();
		};
		const auto shown = [&] { return reader.ttCombo->currentIndex(); };
		reader.addSource(0, 0, u8"動作ログ", "console", "");
		const QString path = u8"C:/A/星あかり.exe";
		CHECK(!reader.knowsGame(path));
		reader.openGame(42, path);
		reader.showGame(42, u8"星あかり");
		for (int id : { 1, 2, 3 }) reader.addSource(id, 42, "A", QString::number(id), "");
		send(1, u8"？？？「？星？が？見？え？る？ね？」");
		CHECK(shown() == 0 && moves == 0);
		send(2, u8"「今夜は、今夜は、星がよく見えるね。」「今夜は、今夜は、星がよく見えるね。」");
		CHECK(shown() == 2 && moves == 1 && reader.sourceForGame() == 2 && reader.knowsGame(path));
		// 繰り返しのない候補が見つかったら選び直し、その後は点数の差だけでは動きません。
		send(3, u8"「今夜は、星がよく見えるね。」");
		CHECK(shown() == 3 && moves == 2);
		send(1, u8"千春は窓を開けて、夜空をずっと見上げていた。遠くで汽笛が鳴った。");
		CHECK(shown() == 3 && moves == 2);
		// 利用者が動作ログや別の候補を選んだ後は、自動で動かしません。
		reader.ttCombo->setCurrentIndex(0);
		send(3, u8"「明日も、ここで会おう。」");
		CHECK(shown() == 0 && moves == 2);
		reader.remember(2);
		reader.ttCombo->setCurrentIndex(2);
		send(3, u8"古い駅に、雨が降っていた。");
		CHECK(shown() == 2 && moves == 2 && reader.sourceForGame() == 2);
		reader.forgetGame(path);
		CHECK(!reader.knowsGame(path));
	}
	{
		// 抽出元が消えるときは画面を動かさず、次の文が届いてから選び直します。
		QSettings settings(dir.filePath("remove.ini"), QSettings::IniFormat);
		QMainWindow window;
		Reader reader;
		reader.setup(&window, settings);
		int moves = 0;
		reader.showSource = [&](int index) { ++moves; reader.ttCombo->setCurrentIndex(index); reader.updateSources(); };
		const auto send = [&](qint64 id, const QString& text) { reader.queuePreview(id, text); reader.refreshSources(); };
		reader.addSource(0, 0, u8"動作ログ", "console", "");
		reader.openGame(42, u8"C:/A/星あかり.exe", "saved");
		reader.showGame(42, u8"星あかり");
		reader.addSource(1, 42, "A", "a", "", "saved");
		reader.addSource(2, 42, "B", "b", "");
		reader.ttCombo->setCurrentIndex(reader.restoredSource());
		for (int i = 0; i < 4; ++i) send(1, QString(u8"「今夜は、星が%1つ見えるね。」").arg(i));
		CHECK(reader.recommendation() == 1 && moves == 0);
		// 関係のない抽出元だけに文が届いても、おすすめは変わりません。
		send(2, u8"千春は窓を開けて、夜空をずっと見上げていた。遠くで汽笛が鳴った。");
		reader.addSource(3, 42, "C", "c", "");
		for (int i = 0; i < 15; ++i) send(3, QString::number(i));
		CHECK(reader.recommendation() == 1);
		// おすすめの文が止まり、別の候補に6文続けて届いたら、おすすめだけを変えます。
		for (int i = 0; i < 5; ++i) send(2, QString(u8"「明日も、駅で%1時に会おう。」").arg(i));
		CHECK(reader.recommendation() == 2 && moves == 0 && reader.recommendButton->isEnabled());
		reader.ttCombo->setCurrentIndex(0);
		reader.updateSources();
		reader.removeSource(1);
		CHECK(moves == 0 && reader.ttCombo->currentIndex() == 0 && reader.recommendation() == 1);
		send(2, u8"「また明日ね。」");
		CHECK(moves == 1 && reader.ttCombo->currentIndex() == 1);
	}
	{
		// 読み進めている間、本文以外の表示が変わらないことを画像で確かめます。
		QSettings settings(dir.filePath("calm.ini"), QSettings::IniFormat);
		QMainWindow window;
		Reader reader;
		reader.setup(&window, settings);
		window.setAttribute(Qt::WA_DontShowOnScreen);
		window.show();
		quint64 sequence = 0;
		reader.showSource = [&](int index) {
			reader.ttCombo->setCurrentIndex(index);
			reader.setGameSource(true);
			reader.refreshSources(true);
			reader.showHistory(u8"前の文\n", sequence);
		};
		reader.addSource(0, 0, u8"動作ログ", "console", "");
		reader.openGame(42, u8"C:/A/星あかり.exe");
		reader.showGame(42, u8"星あかり");
		for (int id = 1; id <= 5; ++id) reader.addSource(id, 42, "A", QString::number(id), "");
		const QStringList story{ u8"「今夜は、星がよく見えるね。」", u8"「うん」", u8"千春は窓を開けて、夜空を見上げた。", u8"「…………」",
			u8"「明日も、ここで会おう。約束だよ、絶対に忘れないでね。」", u8"古い駅に、雨が降っていた。", u8"「えっ？」" };
		QImage before;
		int changes = 0;
		for (int i = 0; i < 40; ++i)
		{
			const auto line = story.at(i % story.size());
			// 名前、本文、少し違う本文、同じ本文、効果音の名前が、少しずつずれて届きます。
			const QStringList arrivals{ i % 2 ? u8"千春" : u8"俺", line, (i % 2 ? u8"千春" : u8"俺") + line, line, i % 5 ? u8"bgm_03" : u8"セーブ" };
			for (int id = 1; id <= 5; ++id)
			{
				reader.queuePreview(id, arrivals.at(id - 1));
				reader.refreshSources();
				if (reader.ttCombo->currentIndex() == id) reader.appendSentence(id, arrivals.at(id - 1), ++sequence);
				app.processEvents();
				auto image = window.grab().toImage().convertToFormat(QImage::Format_RGB32);
				QPainter(&image).fillRect(reader.textOutput->geometry(), Qt::black);
				// 最初の2文で抽出元が決まるまでは数えません。
				if (i >= 2 && image != before) ++changes;
				before = image;
			}
		}
		std::printf("Changes outside the text: %d\n", changes);
		std::fflush(stdout);
		CHECK(changes == 0);
	}
	{
		// ゲーム別の自動保存を、画面の操作と同じ順番で確かめます。
		const auto folder = dir.filePath("log");
		CHECK(QDir().mkpath(folder));
		QSettings settings(folder + "/MojiChan.ini", QSettings::IniFormat);
		QMainWindow window;
		Reader reader;
		reader.setup(&window, settings);
		CHECK(reader.keepsLog());
		const QString path = u8"C:/A/星あかり.exe";
		const auto content = [&] {
			reader.flushLog();
			QFile file(reader.logFile(42));
			return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
		};
		reader.addSource(0, 0, u8"動作ログ", "console", "");
		reader.openGame(42, path);
		reader.processCombo->addItem(u8"星あかり.exe", 42);
		reader.addSource(1, 42, "A", "a", "");
		reader.addSource(2, 42, "B", "b", "");
		CHECK(reader.logFile(42).startsWith(folder + u8"/History/星あかり-"));
		CHECK(reader.logFile(42) != GameLog::fileFor(folder + "/History", u8"C:/B/星あかり.exe"));
		CHECK(reader.logFile(42) == GameLog::fileFor(folder + "/History", u8"c:\\A\\星あかり.exe"));
		// 候補を見ただけでは書きません。次の文が届くと、選ぶ前の文から順に残ります。
		reader.ttCombo->setCurrentIndex(2);
		reader.showHistory(u8"メニュー\n", 5);
		CHECK(content().isEmpty());
		reader.ttCombo->setCurrentIndex(1);
		reader.showHistory(u8"一\r\n二\n", 5);
		reader.appendSentence(1, u8"𠮷野🌟", 11);
		auto saved = content();
		CHECK(saved.startsWith(u8"【") && saved.endsWith(u8"】\n一\r\n二\n𠮷野🌟\n"));
		CHECK(!saved.contains(u8"メニュー"));
		// 別の候補を見ている間に届いた文も、戻ったときに補います。同じ文は二重に書きません。
		reader.ttCombo->setCurrentIndex(2);
		reader.showHistory(u8"メニュー\n", 5);
		reader.ttCombo->setCurrentIndex(1);
		reader.showHistory(u8"一\r\n二\n𠮷野🌟\n三\n", 13);
		CHECK(content() == saved);
		reader.appendSentence(1, u8"四", 15);
		saved += u8"三\n四\n";
		CHECK(content() == saved);
		// 画面の履歴を消しても、保存済みの文章は残ります。
		reader.showHistory({}, 15);
		reader.appendSentence(1, u8"五", 17);
		saved += u8"五\n";
		CHECK(content() == saved);
		// オフの間の文は、オンに戻した後も書きません。
		reader.setKeepsLog(false);
		reader.appendSentence(1, u8"秘密", 20);
		reader.setKeepsLog(true);
		reader.appendSentence(1, u8"六", 22);
		saved += u8"六\n";
		CHECK(content() == saved);
		// ほかのプログラムが書き込みを妨げても、二重にも欠けにもなりません。
		{
			const auto path = QDir::toNativeSeparators(reader.logFile(42)).toStdWString();
			const HANDLE other = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
			CHECK(other != INVALID_HANDLE_VALUE);
			const DWORD end = GetFileSize(other, nullptr);
			CHECK(LockFile(other, end, 0, 1000, 0));
			reader.appendSentence(1, u8"七", 24);
			reader.flushLog();
			CHECK(reader.statusLabel->text() == u8"履歴を自動保存できません");
			CHECK(GetFileSize(other, nullptr) == end);
			CHECK(UnlockFile(other, end, 0, 1000, 0));
			CloseHandle(other);
			// 次の文を待たずに書き直し、表示も元に戻します。
			QEventLoop loop;
			QTimer::singleShot(1500, &loop, &QEventLoop::quit);
			loop.exec();
			CHECK(reader.statusLabel->text() != u8"履歴を自動保存できません");
			QFile file(reader.logFile(42));
			saved += u8"七\n";
			CHECK(file.open(QIODevice::ReadOnly) && QString::fromUtf8(file.readAll()) == saved);
		}
		// 呼び出し元の上位の桁が起動ごとに変わっても、前回の抽出元を見つけます。
		reader.addSource(3, 42, "C", "c", "", "|305419896:7:HS4@10:a.exe");
		reader.remember(3);
		reader.closeGame(42);
		reader.openGame(42, path);
		reader.removeSource(3);
		reader.addSource(4, 42, "C", "c2", "", "|2882360952:7:HS4@10:a.exe");
		CHECK(reader.restoredSource() == 3);
		reader.addSource(5, 42, "D", "d", "", "|2882360953:7:HS4@10:a.exe");
		CHECK(reader.restoredSource() == 3);
		reader.openGame(43, u8"C:/C/旧.exe", "|305419896:7:HS4@10:a.exe");
		reader.addSource(6, 43, "E", "e", "", "|2882360952:7:HS4@10:a.exe");
		reader.processCombo->addItem(u8"旧.exe", 43);
		reader.processCombo->setCurrentIndex(1);
		CHECK(reader.restoredSource() == 5);
		// 書き込めない間の文は残し、書けるようになってから補います。
		GameLog log;
		const auto blocked = folder + "/blocked";
		CHECK(Reader::saveUtf8(blocked, "x").isEmpty());
		log.add(blocked + "/a.txt", u8"文");
		CHECK(!log.flush().isEmpty());
		CHECK(QFile::remove(blocked));
		CHECK(log.flush().isEmpty() && QFileInfo(blocked + "/a.txt").size() == 3);
		CHECK(log.flush().isEmpty() && QFileInfo(blocked + "/a.txt").size() == 3);
	}
	{
		// 更新の確認は、応答の読み取りだけを通信せずに確かめます。
		using namespace Updates;
		const QVersionNumber now(1, 0, 1);
		const auto state = [&](const char* json) { return Updates::read(json, now).state; };
		const auto found = Updates::read(R"({"tag_name":"v1.10.0","html_url":"https://example.com/other.exe"})", now);
		CHECK(found.state == State::Available && found.version == "1.10.0");
		// 応答に別の場所が書かれていても、開くのは自分の配布ページだけです。
		CHECK(found.page == "https://github.com/maahes-gh/MojiChan/releases/tag/v1.10.0");
		CHECK(describe(found) == u8"バージョン1.10.0が公開されています。");
		CHECK(state(R"({"tag_name":"v1.0.1"})") == State::Current && state(R"({"tag_name":"1.0.1.0"})") == State::Current);
		CHECK(state(R"({"tag_name":"v1.0.0"})") == State::Current);
		for (const auto* bad : { "", "{}", "[]", "<html>", R"({"tag_name":"v2.0.0-beta"})", R"({"tag_name":"v2.0.0\n"})", R"({"tag_name":"v2.0/../../x"})",
			R"({"tag_name":"v2"})", R"({"tag_name":"v9999999.0"})", R"({"tag_name":"v2.0","draft":true})", R"({"tag_name":"v2.0","prerelease":true})" })
			CHECK(state(bad) == State::Failed);
		QSettings settings(dir.filePath("about.ini"), QSettings::IniFormat);
		// 初めての起動では問い合わせません。
		CHECK(automatic(settings));
		Updates::start(settings);
		CHECK(latest().state == State::Unchecked && settings.value("First run done").toBool());
		AboutDialog about(nullptr, settings, "MojiChan\nhttps://github.com/maahes-gh/MojiChan");
		auto* check = about.findChild<QCheckBox*>("updateCheck");
		auto* action = about.findChild<QPushButton*>("updateAction");
		CHECK(check && action && check->isChecked() && action->isEnabled() && action->text() == u8"更新を確認");
		check->click();
		CHECK(!automatic(settings));
		// どの結果の説明も、省略されずに読めます。
		about.grab();
		auto* line = about.findChild<QLabel*>("updateState");
		for (const auto kind : { State::Unchecked, State::Checking, State::Current, State::Available, State::NotPublished, State::Failed })
			CHECK(line->fontMetrics().horizontalAdvance(describe({ kind, "10.10.10" })) + 26 <= line->width());
		if (app.arguments().contains("--preview")) CHECK(about.grab().save("about.png"));
	}
	{
		// 動きのあるときも、読んでいる間に変わるのは本文の欄だけです。動きは必ず止まります。
		app.setProperty("still", false);
		QSettings settings(dir.filePath("motion.ini"), QSettings::IniFormat);
		QMainWindow window;
		Reader reader;
		reader.setup(&window, settings);
		window.setAttribute(Qt::WA_DontShowOnScreen);
		window.show();
		const auto wait = [&](int ms) {
			QEventLoop loop;
			QTimer::singleShot(ms, &loop, &QEventLoop::quit);
			loop.exec();
		};
		const auto moving = [&] {
			int count = 0;
			for (auto* motion : window.findChildren<QAbstractAnimation*>()) count += motion->state() == QAbstractAnimation::Running;
			return count;
		};
		reader.addSource(0, 0, u8"動作ログ", "console", "");
		reader.openGame(1, "C:/A/a.exe");
		reader.showGame(1, u8"星あかり");
		reader.addSource(1, 1, "A", "a", "");
		reader.ttCombo->setCurrentIndex(1);
		reader.setGameSource(true);
		const auto around = [&] {
			auto image = window.grab().toImage().convertToFormat(QImage::Format_RGB32);
			QPainter(&image).fillRect(reader.textOutput->geometry(), Qt::black);
			return image;
		};
		// 動き終わった値は、計算の誤差なしで目標と一致します。
		Motion motion(&window, 1, [] {});
		motion.go(0, 40, Ease::Leave);
		wait(120);
		CHECK(motion.now() == 0);
		reader.appendSentence(1, u8"最初の文。", 6);
		wait(1000);
		CHECK(!moving());
		const auto before = around();
		// 新しい文は、左端の帯のほかに何も見えない状態から現れます。
		const auto text = [&] {
			auto image = window.grab().toImage().convertToFormat(QImage::Format_RGB32);
			QPainter(&image).fillRect(QRect(reader.textOutput->geometry().topLeft(), QSize(20, reader.textOutput->height())), Qt::black);
			return image;
		};
		const auto blank = text();
		reader.appendSentence(1, u8"「今夜は、星がよく見えるね。」\n千春は窓を開けた。", 40);
		CHECK(text() == blank);
		for (int i = 0; i < 8; ++i)
		{
			wait(60);
			CHECK(around() == before);
		}
		wait(600);
		const auto plain = [&] {
			for (auto block = reader.textOutput->document()->begin(); block.isValid(); block = block.next())
				if (!block.layout()->formats().isEmpty()) return false;
			return true;
		};
		CHECK(!moving());
		CHECK(plain());
		CHECK(text() != blank || QFontDatabase().families().isEmpty()); // フォントのない環境では文字が描かれません。
		// 早送りで続けて届いても、文は欠けず、動きも溜まりません。
		for (int i = 0; i < 200; ++i) reader.appendSentence(1, QString(u8"%1番目の文。").arg(i), 1000 + i * 20);
		CHECK(plain() && reader.textOutput->toPlainText().endsWith(u8"199番目の文。\n"));
		wait(700);
		CHECK(!moving());
		app.setProperty("still", true);
	}
	QSettings settings(ini, QSettings::IniFormat);
	QMainWindow window;
	Reader reader;
	reader.setup(&window, settings);
	if (app.arguments().contains("--preview"))
	{
		// 配色を途中で空に戻すと、Qtが消えた部品を参照することがあります。そのため、選択画面の見本は最後に作ります。
		reader.setDarkMode(true);
		const bool is64 = sizeof(void*) == 8;
		const auto game = [](DWORD id, const char* exe, const char* title, bool x64, bool known) {
			ProcessInfo info;
			info.processId = id;
			info.processName = exe;
			info.windowTitle = title;
			info.is64Bit = x64;
			info.known = known;
			info.path = "C:/Windows/explorer.exe";
			return info;
		};
		AttachProcessDialog sample(nullptr, { game(12, "station.exe", u8"古い駅の夏", is64, true),
			game(42, "stars.exe", u8"星あかり", is64, false), game(73, "dawn.exe", u8"夜明け", !is64, false) });
		CHECK(sample.grab().save("dialog.png"));
		AttachProcessDialog none(nullptr, {});
		CHECK(none.grab().save("dialog-empty.png"));
		reader.setDarkMode(false);
	}
	CHECK(reader.autoCopyBox->isChecked() && !reader.darkMode());
	CHECK(reader.textOutput->font().pointSize() == 16);
	reader.processCombo->addItem(u8"星あかり.exe", 55);
	reader.addSource(21, 55, "X", "x", "", "saved");
	reader.openGame(55, u8"C:/B/星あかり.exe");
	CHECK(reader.restoredSource() == -1);
	reader.openGame(55, u8"c:/a/星あかり.EXE", "old");
	CHECK(reader.restoredSource() == 0);
	reader.addSource(22, 55, "Y", "y", "", "saved");
	CHECK(reader.restoredSource() == -1);
	reader.removeSource(1);
	reader.forgetGame(u8"C:/B/星あかり.exe");
	CHECK(reader.restoredSource() == 0);
	reader.forgetGame(u8"C:/A/星あかり.exe");
	reader.closeGame(55);
	reader.openGame(55, u8"C:/A/星あかり.exe");
	CHECK(reader.restoredSource() == -1);
	CHECK(!Reader::sameGame("C:/games/game.exe", "C:/games/game.exe.bak"));
	CHECK(!Reader::sameGame("???", "???"));
	for (const auto& [wanted, actual] : { std::pair(2, 8), std::pair(90, 48) })
	{
		QFont font = reader.textOutput->font();
		font.setPointSize(wanted);
		reader.setReadingFont(font);
		CHECK(reader.textOutput->font().pointSize() == actual);
	}
	for (int i = 0; i < 250; ++i)
		reader.addSource(i + 100, 55, "sample", QString::number(i), "");
	QElapsedTimer timer;
	timer.start();
	for (int batch = 0; batch < 40; ++batch)
	{
		for (int i = 0; i < 250; ++i)
			reader.queuePreview(i + 100, QString(u8"「%1 番目の文ですね。」").arg(batch * 250 + i));
		reader.refreshSources();
	}
	CHECK(reader.ttCombo->count() == 251);
	CHECK(reader.ttCombo->currentIndex() == 0);
	CHECK(reader.recommendation() > 0);
	std::printf("250 x 40: %lld ms\n", static_cast<long long>(timer.elapsed()));
	return 0;
}
