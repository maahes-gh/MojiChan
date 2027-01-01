#include "gametarget.h"
#include "mainwindow.h"
#include "reader.h"
#include "edition.h"
#include "handoff.h"
#include "defs.h"
#include "module.h"
#include "../host/host.h"
#include "../host/hookcode.h"
#include "about.h"
#include "attachprocessdialog.h"
#include "updates.h"
#include <shellapi.h>
#include <process.h>
#include <QRegularExpression>
#include <QStringListModel>
#include <QMenu>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QStackedWidget>
#include <QFontDialog>
#include <QHash>
#include <QClipboard>
#include <QProcess>
#include <QTimer>
#include <QDesktopServices>
#include <QUrl>

extern const char* ATTACH;
extern const char* LAUNCH;
extern const char* CONFIG;
extern const char* FORGET;
extern const char* RESTART_AS_ADMIN;
extern const char* ADD_HOOK;
extern const char* REMOVE_HOOKS;
extern const char* SAVE_HOOKS;
extern const char* SEARCH_FOR_HOOKS;
extern const char* SETTINGS;
extern const char* FONT;
extern const char* CLEAR_CURRENT_THREAD;
extern const char* OPEN_LOG;
extern const char* SAVE_LOG;
extern const char* SELECT_PROCESS_INFO;
extern const char* FROM_COMPUTER;
extern const char* PROCESSES;
extern const char* CODE_INFODUMP;
extern const char* FAILED_TO_CREATE_CONFIG_FILE;
extern const char* HOOK_SEARCH_UNSTABLE_WARNING;
extern const char* HOOK_SEARCH_STARTING_VIEW_CONSOLE;
extern const char* SEARCH_CJK;
extern const char* SEARCH_PATTERN;
extern const char* SEARCH_DURATION;
extern const char* SEARCH_MODULE;
extern const char* PATTERN_OFFSET;
extern const char* MIN_ADDRESS;
extern const char* MAX_ADDRESS;
extern const char* STRING_OFFSET;
extern const char* MAX_HOOK_SEARCH_RECORDS;
extern const char* HOOK_SEARCH_FILTER;
extern const char* SEARCH_FOR_TEXT;
extern const char* TEXT;
extern const char* CODEPAGE;
extern const char* START_HOOK_SEARCH;
extern const char* SAVE_SEARCH_RESULTS;
extern const char* TEXT_FILES;
extern const char* DOUBLE_CLICK_TO_REMOVE_HOOK;
extern const char* SAVE_SETTINGS;
extern const char* USE_JP_LOCALE;
extern const char* FILTER_REPETITION;
extern const char* AUTO_ATTACH;
extern const char* JP_LOCALE_PROMPT;
extern const char* JP_LOCALE_ALWAYS;
extern const char* JP_LOCALE_NEVER;
extern const char* ATTACH_SAVED_ONLY;
extern const char* SHOW_SYSTEM_PROCESSES;
extern const char* DEFAULT_CODEPAGE;
extern const char* FLUSH_DELAY;
extern const char* FLUSH_DELAY_SPACING;
extern const char* FLUSH_DELAY_SPACING_OFF;
extern const char* FLUSH_DELAY_SPACING_SPACE;
extern const char* FLUSH_DELAY_SPACING_NEWLINE;
extern const char* MAX_BUFFER_SIZE;
extern const char* MAX_HISTORY_SIZE;
extern const char* LIMIT_STRING_LENGTH;
extern const char* CONFIG_JP_LOCALE;
extern const wchar_t* ABOUT;
extern const wchar_t* CL_OPTIONS;
extern const wchar_t* LAUNCH_FAILED;
extern const wchar_t* INVALID_CODE;

namespace
{
	constexpr auto HOOK_SAVE_FILE = u8"SavedHooks.txt";
	constexpr auto GAME_SAVE_FILE = u8"SavedGames.txt";
	constexpr auto KEY_FILTER_REPETITION = u8"Filter repetition";
	constexpr auto KEY_AUTO_ATTACH = u8"Auto attach";
	constexpr auto KEY_ATTACH_SAVED_ONLY = u8"Auto attach (saved only)";
	constexpr auto KEY_SHOW_SYSTEM_PROCESSES = u8"Show system processes";
	constexpr auto KEY_FLUSH_DELAY_SPACING = u8"Flush delay string spacing";
	constexpr auto KEY_MAX_BUFFER_SIZE = u8"Max buffer size";
	constexpr auto KEY_FLUSH_DELAY = u8"Flush delay";
	constexpr auto KEY_MAX_HISTORY_SIZE = u8"Max history size";
	constexpr auto KEY_LIMIT_STRING_LENGTH = u8"Limit string length (0=Off)";
	constexpr auto KEY_DEFAULT_CODEPAGE = u8"Default codepage";
	constexpr auto KEY_CONFIG_JP_LOCALE = u8"Launch with JP locale";


	enum LaunchWithJapaneseLocale { PROMPT, ALWAYS, NEVER };

	Reader ui;
	std::atomic<DWORD> selectedProcessId = 0;
	Synchronized<std::unordered_set<DWORD>> alreadyAttached;
	std::atomic<bool> autoAttach{ false }, autoAttachSavedOnly{ false };
	std::atomic<bool> showSystemProcesses{ false };
	TextThread* current = nullptr;
	std::atomic<int64_t> selectedHandle{ -1 };
	MainWindow* This = nullptr;

	void FindHooks();

	bool IsRunningAsAdmin()
	{
		BOOL isAdmin = FALSE;
		PSID administratorsGroup = nullptr;
		SID_IDENTIFIER_AUTHORITY ntAuthority = SECURITY_NT_AUTHORITY;

		if (AllocateAndInitializeSid(&ntAuthority, 2, SECURITY_BUILTIN_DOMAIN_RID,
			DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &administratorsGroup))
		{
			CheckTokenMembership(nullptr, administratorsGroup, &isAdmin);
			FreeSid(administratorsGroup);
		}
		return isAdmin != FALSE;
	}

	void RestartAsAdmin()
	{
		wchar_t exePath[MAX_PATH];
		GetModuleFileNameW(nullptr, exePath, MAX_PATH);

		SHELLEXECUTEINFOW sei = { sizeof(sei) };
		sei.lpVerb = L"runas";
		sei.lpFile = exePath;
		sei.lpParameters = L"--restarted"; // 閉じる途中のこの画面に処理を渡さず、新しく開きます。
		sei.hwnd = nullptr;
		sei.nShow = SW_NORMAL;

		if (ShellExecuteExW(&sei))
		{
			QApplication::quit();
		}
	}

	QString TextThreadString(TextThread& thread)
	{
		return QString("%1:%2:%3:%4:%5: %6").arg(
			QString::number(thread.handle, 16),
			QString::number(thread.tp.processId, 16),
			QString::number(thread.tp.addr, 16),
			QString::number(thread.tp.ctx, 16),
			QString::number(thread.tp.ctx2, 16)
		).toUpper().arg(S(thread.name));
	}

	ThreadParam ParseTextThreadString(QString ttString)
	{
		auto threadParam = ttString.splitRef(":");
		return { threadParam[1].toUInt(nullptr, 16), threadParam[2].toULongLong(nullptr, 16), threadParam[3].toULongLong(nullptr, 16), threadParam[4].toULongLong(nullptr, 16) };
	}

	void AttachSavedProcesses()
	{
		std::unordered_set<std::wstring> attachTargets;
		if (autoAttach)
			for (auto process : QString(QTextFile(GAME_SAVE_FILE, QIODevice::ReadOnly).readAll()).split("\n", QString::SkipEmptyParts))
				attachTargets.insert(S(process));
		if (autoAttachSavedOnly)
			for (auto process : QString(QTextFile(HOOK_SAVE_FILE, QIODevice::ReadOnly).readAll()).split("\n", QString::SkipEmptyParts))
				attachTargets.insert(S(process.split(" , ")[0]));

		if (!attachTargets.empty())
			for (auto [processId, processName] : GetAllProcesses())
				if (processName && attachTargets.count(processName.value()) > 0 && alreadyAttached->count(processId) == 0) Host::InjectProcess(processId);
	}

	std::optional<std::wstring> UserSelectedProcess()
	{
		QStringList savedProcesses = QString::fromUtf8(QTextFile(GAME_SAVE_FILE, QIODevice::ReadOnly).readAll()).split("\n", QString::SkipEmptyParts);
		std::reverse(savedProcesses.begin(), savedProcesses.end());
		savedProcesses.removeDuplicates();
		savedProcesses.insert(1, FROM_COMPUTER);
		QString process = QInputDialog::getItem(This, LAUNCH, SELECT_PROCESS_INFO, savedProcesses, 0, true, &ok, Qt::WindowCloseButtonHint);
		if (process == FROM_COMPUTER) process = QDir::toNativeSeparators(QFileDialog::getOpenFileName(This, LAUNCH, "/", PROCESSES));
		if (ok && process.contains('\\')) return S(process);
		return {};
	}

	void ViewThread(int index)
	{
		if (index < 0 || index >= ui.ttCombo->count()) return;
		ui.ttCombo->setCurrentIndex(index);
		current = &Host::GetThread(ParseTextThreadString(ui.ttCombo->itemData(index).toString()));
		selectedHandle = current->handle;
		ui.setGameSource(current->tp.processId != 0);
		ui.updateSources();
		QString text;
		uint64_t sequence;
		{
			auto history = current->storage.Acquire();
			text = S(history->text);
			sequence = history->sequence;
		}
		sanitize(text);
		ui.showHistory(text, sequence);
	}

	void RestoreSelection()
	{
		const int index = ui.sourceForGame();
		if (index >= 0 && index != ui.ttCombo->currentIndex()) ViewThread(index);
	}

	void AttachProcess(DWORD review = 0)
	{
		ProcessList processes(showSystemProcesses, [](const QString& path) { return ui.knowsGame(path); });
		AttachProcessDialog attachProcessDialog(This, processes.read(), [&processes] { return processes.read(); });
		if (review) attachProcessDialog.reviewSelection(review);
		if (attachProcessDialog.exec())
		{
			DWORD processId = attachProcessDialog.SelectedProcessId();
			if (processId && attachProcessDialog.needsOtherEdition())
			{
				const auto edition = Edition::locate(QCoreApplication::applicationDirPath(), x64);
				if (edition.companion.isEmpty())
				{
					QMessageBox::information(This, ATTACH, x64
						? u8"このゲームには32ビット版が必要です。同梱の32ビット版が見つかりません。"
						: u8"このゲームには64ビット版が必要です。同梱の64ビット版が見つかりません。");
					return;
				}
				if (ShowExistingWindow(!x64, processId)) return;
				ui.syncSettings();
				// もう一方の画面に候補を表示するだけです。自動接続用の引数は渡しません。
				if (!QProcess::startDetached(edition.companion, { "--review-game", QString::number(processId) },
					QFileInfo(edition.companion).absolutePath()))
					QMessageBox::warning(This, ATTACH, u8"対応版を開けませんでした。MojiChanのフォルダーを丸ごと移動したか確かめてください。");
				return;
			}
			if (processId) Host::InjectProcess(processId);
		}
	}

	void LaunchProcess()
	{
		std::wstring process;
		if (auto selected = UserSelectedProcess()) process = selected.value();
		else return;
		std::wstring path = std::wstring(process).erase(process.rfind(L'\\'));

		PROCESS_INFORMATION info = {};
		auto useLocale = Settings().value(KEY_CONFIG_JP_LOCALE, PROMPT).toInt();
		if (!x64 && (useLocale == ALWAYS || (useLocale == PROMPT && QMessageBox::question(This, LAUNCH, USE_JP_LOCALE) == QMessageBox::Yes)))
		{
			if (HMODULE localeEmulator = LoadLibraryW(L"LoaderDll"))
			{
				// https://github.com/xupefei/Locale-Emulator/blob/aa99dec3b25708e676c90acf5fed9beaac319160/LEProc/LoaderWrapper.cs#L252
				struct
				{
					ULONG AnsiCodePage = SHIFT_JIS;
					ULONG OemCodePage = SHIFT_JIS;
					ULONG LocaleID = LANG_JAPANESE;
					ULONG DefaultCharset = SHIFTJIS_CHARSET;
					ULONG HookUiLanguageApi = FALSE;
					WCHAR DefaultFaceName[LF_FACESIZE] = {};
					TIME_ZONE_INFORMATION Timezone;
					ULONG64 Unused = 0;
				} LEB;
				GetTimeZoneInformation(&LEB.Timezone);
				((LONG(__stdcall*)(decltype(&LEB), LPCWSTR appName, LPWSTR commandLine, LPCWSTR currentDir, void*, void*, PROCESS_INFORMATION*, void*, void*, void*, void*))
					GetProcAddress(localeEmulator, "LeCreateProcess"))(&LEB, process.c_str(), NULL, path.c_str(), NULL, NULL, &info, NULL, NULL, NULL, NULL);
			}
		}
		if (info.hProcess == NULL)
		{
			STARTUPINFOW DUMMY = { sizeof(DUMMY) };
			CreateProcessW(process.c_str(), NULL, nullptr, nullptr, FALSE, 0, nullptr, path.c_str(), &DUMMY, &info);
		}
		if (info.hProcess == NULL) return Host::AddConsoleOutput(LAUNCH_FAILED);
		Host::InjectProcess(info.dwProcessId);
		CloseHandle(info.hProcess);
		CloseHandle(info.hThread);
	}

	void ConfigureProcess()
	{
		if (auto processName = GetModuleFilename(selectedProcessId)) if (int last = processName->rfind(L'\\') + 1)
		{
			std::wstring configFile = std::wstring(processName.value()).replace(last, std::string::npos, GAME_CONFIG_FILE);
			if (!std::filesystem::exists(configFile)) QTextFile(S(configFile), QFile::WriteOnly).write("see https://github.com/Artikash/Textractor/wiki/Game-configuration-file");
			if (std::filesystem::exists(configFile)) _wspawnlp(_P_DETACH, L"notepad", L"notepad", configFile.c_str(), NULL);
			else QMessageBox::critical(This, CONFIG, QString(FAILED_TO_CREATE_CONFIG_FILE).arg(S(configFile)));
		}
	}

	void DetachProcess()
	{
		try { Host::DetachProcess(selectedProcessId); }
		catch (std::out_of_range) {}
	}

	void ForgetProcess()
	{
		auto processName = GetModuleFilename(selectedProcessId);
		if (!processName) processName = UserSelectedProcess();
		DetachProcess();
		if (!processName) return;
		const auto path = S(processName.value());
		for (auto file : { GAME_SAVE_FILE, HOOK_SAVE_FILE })
		{
			if (!QFile::exists(file)) continue;
			QFile input(file);
			if (!input.open(QIODevice::ReadOnly | QIODevice::Text))
			{
				QMessageBox::warning(This, FORGET, input.errorString());
				return;
			}
			const auto data = input.readAll();
			if (input.error() != QFileDevice::NoError)
			{
				QMessageBox::warning(This, FORGET, input.errorString());
				return;
			}
			input.close();
			QStringList lines = QString::fromUtf8(data).split("\n", QString::SkipEmptyParts);
			lines.erase(std::remove_if(lines.begin(), lines.end(), [&](const QString& line) {
				return Reader::sameGame(QString(file) == GAME_SAVE_FILE ? line : line.section(" , ", 0, 0), path);
			}), lines.end());
			const auto error = Reader::saveUtf8(file, lines.isEmpty() ? QString() : lines.join("\n") + "\n");
			if (!error.isEmpty())
			{
				QMessageBox::warning(This, FORGET, error);
				return;
			}
		}
		ui.forgetGame(path);
	}

	void AddHook(QString hook)
	{
		if (QString hookCode = QInputDialog::getText(This, ADD_HOOK, CODE_INFODUMP, QLineEdit::Normal, hook, &ok, Qt::WindowCloseButtonHint); ok)
			if (hookCode.startsWith("S") || hookCode.startsWith("/S")) FindHooks(); // backwards compatibility for old hook search UX
			else if (auto hp = HookCode::Parse(S(hookCode))) try { Host::InsertHook(selectedProcessId, hp.value()); } catch (std::out_of_range) {}
			else Host::AddConsoleOutput(INVALID_CODE);
	}

	void AddHook()
	{
		AddHook("");
	}

	void RemoveHooks()
	{
		DWORD processId = selectedProcessId;
		std::unordered_map<uint64_t, HookParam> hooks;
		for (int i = 0; i < ui.ttCombo->count(); ++i)
		{
			ThreadParam tp = ParseTextThreadString(ui.ttCombo->itemData(i).toString());
			if (tp.processId == selectedProcessId) hooks[tp.addr] = Host::GetThread(tp).hp;
		}
		auto hookList = new QListWidget(This);
		hookList->setWindowFlags(Qt::Window | Qt::WindowCloseButtonHint);
		hookList->setAttribute(Qt::WA_DeleteOnClose);
		hookList->setMinimumSize({ 300, 50 });
		hookList->setWindowTitle(DOUBLE_CLICK_TO_REMOVE_HOOK);
		for (auto [address, hp] : hooks) new QListWidgetItem(QString(hp.name) + "@" + QString::number(address, 16), hookList);
		QObject::connect(hookList, &QListWidget::itemDoubleClicked, [processId, hookList](QListWidgetItem* item)
		{
			try
			{
				Host::RemoveHook(processId, item->text().split("@")[1].toULongLong(nullptr, 16));
				delete item;
			}
			catch (std::out_of_range) { hookList->close(); }
		});
		hookList->show();
	}

	void SaveHooks()
	{
		auto processName = GetModuleFilename(selectedProcessId);
		if (!processName) return;
		QHash<uint64_t, QString> hookCodes;
		for (int i = 0; i < ui.ttCombo->count(); ++i)
		{
			ThreadParam tp = ParseTextThreadString(ui.ttCombo->itemData(i).toString());
			if (tp.processId == selectedProcessId)
			{
				HookParam hp = Host::GetThread(tp).hp;
				if (!(hp.type & HOOK_ENGINE)) hookCodes[tp.addr] = S(HookCode::Generate(hp, tp.processId));
			}
		}
		auto hookInfo = QStringList() << S(processName.value()) << hookCodes.values();
		ThreadParam tp = current->tp;
		if (tp.processId == selectedProcessId) hookInfo << QString("|%1:%2:%3").arg(tp.ctx).arg(tp.ctx2).arg(S(HookCode::Generate(current->hp, tp.processId)));
		QTextFile(HOOK_SAVE_FILE, QIODevice::WriteOnly | QIODevice::Append).write((hookInfo.join(" , ") + "\n").toUtf8());
	}

	void FindHooks()
	{
		QMessageBox::information(This, SEARCH_FOR_HOOKS, HOOK_SEARCH_UNSTABLE_WARNING);

		DWORD processId = selectedProcessId;
		SearchParam sp = {};
		sp.codepage = Host::defaultCodepage;
		bool searchForText = false, customSettings = false;
		QRegularExpression filter(".", QRegularExpression::UseUnicodePropertiesOption | QRegularExpression::DotMatchesEverythingOption);

		QDialog dialog(This, Qt::WindowCloseButtonHint);
		QFormLayout layout(&dialog);
		Check asianCheck(SEARCH_CJK, &dialog);
		layout.addRow(&asianCheck);
		QDialogButtonBox confirm(QDialogButtonBox::Ok | QDialogButtonBox::Help | QDialogButtonBox::Retry, &dialog);
		layout.addRow(&confirm);
		confirm.button(QDialogButtonBox::Ok)->setText(START_HOOK_SEARCH);
		confirm.button(QDialogButtonBox::Retry)->setText(SEARCH_FOR_TEXT);
		confirm.button(QDialogButtonBox::Help)->setText(SETTINGS);
		QObject::connect(&confirm, &QDialogButtonBox::clicked, [&](QAbstractButton* button)
		{
			if (button == confirm.button(QDialogButtonBox::Retry)) searchForText = true;
			if (button == confirm.button(QDialogButtonBox::Help)) customSettings = true;
			dialog.accept();
		});
		dialog.setWindowTitle(SEARCH_FOR_HOOKS);
		if (!dialog.exec()) return;

		if (searchForText)
		{
			QDialog dialog(This, Qt::WindowCloseButtonHint);
			QFormLayout layout(&dialog);
			QLineEdit textEdit(&dialog);
			layout.addRow(TEXT, &textEdit);
			Number codepageSpin(&dialog);
			codepageSpin.setMaximum(INT_MAX);
			codepageSpin.setValue(sp.codepage);
			layout.addRow(CODEPAGE, &codepageSpin);
			QDialogButtonBox confirm(QDialogButtonBox::Ok);
			QObject::connect(&confirm, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
			layout.addRow(&confirm);
			if (!dialog.exec()) return;
			wcsncpy_s(sp.text, S(textEdit.text()).c_str(), PATTERN_SIZE - 1);
			try
			{
				Host::FindHooks(selectedProcessId, sp);
				ViewThread(0);
			} catch (std::out_of_range) {}
			return;
		}

		filter.setPattern(asianCheck.isChecked() ? "[\\x{3000}-\\x{a000}]{4,}" : "[\\x{0020}-\\x{1000}]{4,}");
		if (customSettings)
		{
			QDialog dialog(This, Qt::WindowCloseButtonHint);
			QFormLayout layout(&dialog);
			QLineEdit patternEdit(x64 ? "CC CC 48 89" : "55 8B EC", &dialog);
			assert(QByteArray::fromHex(patternEdit.text().toUtf8()) == QByteArray((const char*)sp.pattern, sp.length));
			layout.addRow(SEARCH_PATTERN, &patternEdit);
			for (auto [value, label] : Array<int&, const char*>{
				{ sp.searchTime, SEARCH_DURATION },
				{ sp.offset, PATTERN_OFFSET },
				{ sp.maxRecords, MAX_HOOK_SEARCH_RECORDS },
				{ sp.codepage, CODEPAGE },
			})
			{
				auto spinBox = new Number(&dialog);
				spinBox->setMaximum(INT_MAX);
				spinBox->setValue(value);
				layout.addRow(label, spinBox);
				QObject::connect(spinBox, qOverload<int>(&QSpinBox::valueChanged), [&value](int newValue) { value = newValue; });
			}
			QLineEdit boundEdit(QFileInfo(S(GetModuleFilename(selectedProcessId).value_or(L""))).fileName(), &dialog);
			layout.addRow(SEARCH_MODULE, &boundEdit);
			for (auto [value, label] : Array<uintptr_t&, const char*>{
				{ sp.minAddress, MIN_ADDRESS },
				{ sp.maxAddress, MAX_ADDRESS },
				{ sp.padding, STRING_OFFSET },
			})
			{
				auto edit = new QLineEdit(QString::number(value, 16), &dialog);
				layout.addRow(label, edit);
				QObject::connect(edit, &QLineEdit::textEdited, [&value](QString text) { if (uintptr_t newValue = text.toULongLong(&ok, 16); ok) value = newValue; });
			}
			QLineEdit filterEdit(filter.pattern(), &dialog);
			layout.addRow(HOOK_SEARCH_FILTER, &filterEdit);
			QPushButton startButton(START_HOOK_SEARCH, &dialog);
			layout.addWidget(&startButton);
			QObject::connect(&startButton, &QPushButton::clicked, &dialog, &QDialog::accept);
			if (!dialog.exec()) return;
			if (patternEdit.text().contains('.'))
			{
				wcsncpy_s(sp.exportModule, S(patternEdit.text()).c_str(), MAX_MODULE_SIZE - 1);
				sp.length = 1;
			}
			else
			{
				QByteArray pattern = QByteArray::fromHex(patternEdit.text().replace("??", QString::number(XX, 16)).toUtf8());
				memcpy(sp.pattern, pattern.data(), sp.length = min(pattern.size(), PATTERN_SIZE));
			}
			wcsncpy_s(sp.boundaryModule, S(boundEdit.text()).c_str(), MAX_MODULE_SIZE - 1);
			filter.setPattern(filterEdit.text());
			if (!filter.isValid()) filter.setPattern(".");
		}
		else
		{
			sp.length = 0; // use default
		}
		filter.optimize();

		auto hooks = std::make_shared<QStringList>();
		try
		{
			Host::FindHooks(processId, sp,
				[hooks, filter](HookParam hp, std::wstring text) { if (filter.match(S(text)).hasMatch()) *hooks << sanitize(S(HookCode::Generate(hp) + L" => " + text)); });
		}
		catch (std::out_of_range) { return; }
		ViewThread(0);
		std::thread([hooks]
		{
			for (int lastSize = 0; hooks->size() == 0 || hooks->size() != lastSize; Sleep(2000)) lastSize = hooks->size();

			QString saveFileName;
			QMetaObject::invokeMethod(This, [&]
			{
				auto hookList = new QListView(This);
				hookList->setWindowFlags(Qt::Window | Qt::WindowCloseButtonHint);
				hookList->setAttribute(Qt::WA_DeleteOnClose);
				hookList->resize({ 750, 300 });
				hookList->setWindowTitle(SEARCH_FOR_HOOKS);
				if (hooks->size() > 5'000)
				{
					hookList->setUniformItemSizes(true); // they aren't actually uniform, but this improves performance
					hooks->push_back(QString(2000, '-')); // dumb hack: with uniform item sizes, the last item is assumed to be the largest
				}
				hookList->setModel(new QStringListModel(*hooks, hookList));
				QObject::connect(hookList, &QListView::clicked, [](QModelIndex i) { AddHook(i.data().toString().split(" => ")[0]); });
				hookList->show();

				saveFileName = QFileDialog::getSaveFileName(This, SAVE_SEARCH_RESULTS, "./results.txt", TEXT_FILES);
			}, Qt::BlockingQueuedConnection);
			if (!saveFileName.isEmpty())
			{
				QTextFile saveFile(saveFileName, QIODevice::WriteOnly | QIODevice::Truncate);
				for (auto hook = hooks->cbegin(); hook != hooks->cend(); ++hook) saveFile.write(hook->toUtf8().append('\n')); // QStringList::begin() makes a copy
			}
			hooks->clear();
		}).detach();
		QMessageBox::information(This, SEARCH_FOR_HOOKS, HOOK_SEARCH_STARTING_VIEW_CONSOLE);
	}

	void OpenLog()
	{
		ui.flushLog();
		const auto file = ui.logFile(selectedProcessId);
		const auto target = !file.isEmpty() ? file : ui.logFolder();
		if (QFileInfo::exists(target)) QDesktopServices::openUrl(QUrl::fromLocalFile(target));
		else QMessageBox::information(This, OPEN_LOG, u8"保存した履歴はまだありません。\n「抽出元」を選ぶと、次に届いた文章から自動で保存します。");
	}

	void OpenSettings()
	{
		QDialog dialog(This, Qt::WindowCloseButtonHint);
		Settings settings(&dialog);
		auto* rows = new QVBoxLayout(&dialog);
		rows->setContentsMargins(22, 20, 22, 18);
		rows->setSpacing(16);
		auto* tabs = new Segments(&dialog);
		auto* pages = new QStackedWidget(&dialog);
		auto* save = new Button(SAVE_SETTINGS, &dialog);
		QWidget* last = save;
		// 見出しごとの欄を作ります。保存する処理は、欄を作るときに一緒に決めます。
		const auto page = [&](const char* name) {
			tabs->add(name);
			auto* widget = new QWidget(pages);
			auto* form = new QFormLayout(widget);
			form->setContentsMargins(2, 4, 2, 0);
			form->setHorizontalSpacing(24);
			form->setVerticalSpacing(12);
			pages->addWidget(widget);
			return form;
		};
		const auto check = [&](QFormLayout* form, const char* label, bool on, auto store) {
			auto* box = new Check(label, &dialog);
			last = box;
			box->setChecked(on);
			form->addRow(box);
			QObject::connect(save, &QPushButton::clicked, box, [box, store] { store(box->isChecked()); });
		};
		const auto flag = [&](QFormLayout* form, const char* label, std::atomic<bool>& value, const char* key) {
			check(form, label, value, [&settings, &value, key](bool on) { settings.setValue(key, value = on); });
		};
		const auto number = [&](QFormLayout* form, const char* label, std::atomic<int>& value, const char* key) {
			auto* box = new Number(&dialog);
			last = box;
			box->setMaximum(INT_MAX);
			box->setValue(value);
			form->addRow(label, box);
			QObject::connect(save, &QPushButton::clicked, box, [&settings, &value, box, key] { settings.setValue(key, value = box->value()); });
		};
		const auto choice = [&](QFormLayout* form, const char* label, const QStringList& names, int now, auto store) {
			auto* box = new Choice(&dialog);
			last = box;
			box->addItems(names);
			box->setCurrentIndex(now);
			form->addRow(label, box);
			QObject::connect(save, &QPushButton::clicked, box, [box, store] { store(box->currentIndex()); });
		};

		auto* reading = page(u8"読む");
		ui.addDisplaySettings(&dialog, reading);
		check(reading, SAVE_LOG, ui.keepsLog(), [](bool on) { ui.setKeepsLog(on); });
		flag(reading, FILTER_REPETITION, TextThread::filterRepetition, KEY_FILTER_REPETITION);

		auto* joining = page(u8"接続");
		flag(joining, AUTO_ATTACH, autoAttach, KEY_AUTO_ATTACH);
		flag(joining, ATTACH_SAVED_ONLY, autoAttachSavedOnly, KEY_ATTACH_SAVED_ONLY);
		flag(joining, SHOW_SYSTEM_PROCESSES, showSystemProcesses, KEY_SHOW_SYSTEM_PROCESSES);
		static_assert(PROMPT == 0 && ALWAYS == 1 && NEVER == 2);
		choice(joining, CONFIG_JP_LOCALE, { JP_LOCALE_PROMPT, JP_LOCALE_ALWAYS, JP_LOCALE_NEVER }, settings.value(KEY_CONFIG_JP_LOCALE, PROMPT).toInt(),
			[&settings](int index) { settings.setValue(KEY_CONFIG_JP_LOCALE, index); });

		auto* details = page(u8"くわしい設定");
		number(details, FLUSH_DELAY, TextThread::flushDelay, KEY_FLUSH_DELAY);
		choice(details, FLUSH_DELAY_SPACING, { FLUSH_DELAY_SPACING_OFF, FLUSH_DELAY_SPACING_SPACE, FLUSH_DELAY_SPACING_NEWLINE }, TextThread::flushDelaySpacing,
			[&settings](int index) { settings.setValue(KEY_FLUSH_DELAY_SPACING, TextThread::flushDelaySpacing = index); });
		number(details, DEFAULT_CODEPAGE, Host::defaultCodepage, KEY_DEFAULT_CODEPAGE);
		number(details, MAX_BUFFER_SIZE, TextThread::maxBufferSize, KEY_MAX_BUFFER_SIZE);
		number(details, MAX_HISTORY_SIZE, TextThread::maxHistorySize, KEY_MAX_HISTORY_SIZE);
		number(details, LIMIT_STRING_LENGTH, TextThread::limitStringLength, KEY_LIMIT_STRING_LENGTH);

		tabs->changed = [pages](int index, bool forward) { Scene::slide(pages, forward, [pages, index] { pages->setCurrentIndex(index); }); };
		// 最後につなぎ、すべての欄を保存してから閉じます。
		QObject::connect(save, &QPushButton::clicked, &dialog, &QDialog::accept);
		auto* bottom = new QHBoxLayout;
		bottom->addStretch();
		bottom->addWidget(save);
		rows->addWidget(tabs, 0, Qt::AlignLeft);
		rows->addWidget(pages, 1);
		rows->addLayout(bottom);
		QWidget::setTabOrder(last, save); // 先に作った保存ボタンを、Tabキーで移る順の最後にします。
		dialog.setWindowTitle(SETTINGS);
		dialog.exec();
	}

	QSettings* shared = nullptr; // 32ビット版と64ビット版で共通の設定

	void OpenAbout()
	{
		AboutDialog(This, *shared, S(ABOUT)).exec();
	}

	void ProcessConnected(DWORD processId)
	{
		alreadyAttached->insert(processId);

		QString process = S(GetModuleFilename(processId).value_or(L"???"));
		const auto records = QString::fromUtf8(QTextFile(HOOK_SAVE_FILE, QIODevice::ReadOnly).readAll()).split("\n", QString::SkipEmptyParts);
		const auto match = std::find_if(records.crbegin(), records.crend(), [&](const QString& line) {
			return Reader::sameGame(line.section(" , ", 0, 0), process);
		});
		const auto saved = match == records.crend() ? QStringList() : match->split(" , ").mid(1);
		const QString previous = !saved.isEmpty() && saved.last().startsWith('|') ? saved.last() : QString();
		// 画面にはゲームの題名を出します。実行ファイルの場所と番号は、名前にマウスを重ねると確認できます。
		const QString title = S(GetProcessMainWindowTitle(processId).value_or(L"")).simplified();
		const QString name = title.isEmpty() ? QFileInfo(process).completeBaseName() : title;
		QMetaObject::invokeMethod(This, [process, processId, previous, name]
		{
			ui.openGame(processId, process, previous);
			ui.showGame(processId, name, QString(u8"%1\nプロセスID: %2").arg(process).arg(processId));
		});
		if (process == "???") return;
		QTextFile(GAME_SAVE_FILE, QIODevice::WriteOnly | QIODevice::Append).write((process + "\n").toUtf8());
		for (const auto& info : saved)
			if (!info.startsWith('|'))
				if (auto hp = HookCode::Parse(S(info))) Host::InsertHook(processId, hp.value());
	}

	void ProcessDisconnected(DWORD processId)
	{
		QMetaObject::invokeMethod(This, [processId]
		{
			ui.closeGame(processId);
			ui.processCombo->removeItem(ui.processCombo->findData(uint(processId)));
		}, Qt::BlockingQueuedConnection);
	}

	void ThreadAdded(TextThread& thread)
	{
		std::wstring threadCode = HookCode::Generate(thread.hp, thread.tp.processId);
		const auto identity = QString("|%1:%2:%3").arg(thread.tp.ctx).arg(thread.tp.ctx2).arg(S(threadCode));
		const QString label = thread.tp.processId ? QString(u8"候補 %1　%2").arg(thread.handle).arg(S(thread.name)) : QString(u8"動作ログ");
		QMetaObject::invokeMethod(This, [identity, label, key = TextThreadString(thread), code = S(threadCode),
			id = thread.handle, process = thread.tp.processId]
		{
			ui.addSource(id, process, label, key, key + " " + code, identity);
			if (process && process == selectedProcessId) RestoreSelection();
		});
	}

	void ThreadRemoved(TextThread& thread)
	{
		QMetaObject::invokeMethod(This, [ttString = TextThreadString(thread)]
		{
			int threadIndex = ui.ttCombo->findData(ttString);
			if (threadIndex < 0) return;
			if (threadIndex == ui.ttCombo->currentIndex())
				ViewThread(0);
			ui.removeSource(threadIndex);
			RestoreSelection();
		}, Qt::BlockingQueuedConnection);
	}

	void SentenceReceived(TextThread& thread, const std::wstring& sentence, uint64_t sequence)
	{
		if (thread.tp.processId != 0)
		{
			auto preview = QString::fromWCharArray(sentence.data(), int((std::min)(sentence.size(), size_t(160))));
			sanitize(preview);
			ui.queuePreview(thread.handle, std::move(preview));
		}
		if (thread.handle == selectedHandle.load()) QMetaObject::invokeMethod(This,
			[handle = thread.handle, text = S(sentence), sequence]() mutable
		{
			// 受信から表示までの間に抽出元を切り替えた場合は、履歴にだけ残す。
			if (handle != selectedHandle.load()) return;
			sanitize(text);
			if (ui.appendSentence(handle, text, sequence)) QApplication::clipboard()->setText(text);
		});
	}

	void OutputContextMenu(QPoint point)
	{
		std::unique_ptr<QMenu> menu(ui.textOutput->createStandardContextMenu());
		menu->addAction(FONT, [] {
			const auto font = QFontDialog::getFont(&ok, ui.textOutput->font(), This, FONT);
			if (ok) ui.setReadingFont(font);
		});
		menu->addAction(CLEAR_CURRENT_THREAD, [] {
			if (current) {
				uint64_t sequence;
				{
					auto history = current->storage.Acquire();
					history->text.clear();
					sequence = history->sequence;
				}
				ui.showHistory({}, sequence);
			}
		});
		menu->exec(ui.textOutput->mapToGlobal(point));
	}

	void ShowUsageInParentConsole()
	{
		if (!AttachConsole(ATTACH_PARENT_PROCESS)) return;
		HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
		WriteConsoleW(output, L"\n", 1, DUMMY, NULL);
		WriteConsoleW(output, CL_OPTIONS, (DWORD)wcslen(CL_OPTIONS), DUMMY, NULL);
		WriteConsoleW(output, L"\n", 1, DUMMY, NULL);
		FreeConsole();
	}
}

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
	This = this;
	const auto edition = Edition::locate(QCoreApplication::applicationDirPath(), x64);
	shared = new QSettings(edition.preferences, QSettings::IniFormat, this);
	ui.setup(this, *shared);
	setWindowTitle(MainWindowTitle(x64));
	// 管理者として動いているときも、普通に起動した側から画面を呼び出せるようにします。
	ChangeWindowMessageFilterEx(reinterpret_cast<HWND>(winId()), ReviewGameMessage(), MSGFLT_ALLOW, nullptr);

	Settings settings;
	connect(ui.attachButton, &QPushButton::clicked, this, [] { AttachProcess(); });
	connect(ui.detachButton, &QPushButton::clicked, this, DetachProcess);
	connect(ui.settingsButton, &QPushButton::clicked, this, OpenSettings);
	auto advanced = new QMenu(this);
	ui.advancedButton->setMenu(advanced);
	ui.centralWidget->alignControls(); // メニューの矢印の分だけ広がった幅に合わせます。
	advanced->addAction(OPEN_LOG, OpenLog);
	advanced->addSeparator();
	advanced->addAction(LAUNCH, LaunchProcess);
	advanced->addAction(CONFIG, ConfigureProcess);
	advanced->addSeparator();
	advanced->addAction(ADD_HOOK, [] { AddHook(); });
	advanced->addAction(REMOVE_HOOKS, RemoveHooks);
	advanced->addAction(SAVE_HOOKS, SaveHooks);
	advanced->addAction(SEARCH_FOR_HOOKS, FindHooks);
	advanced->addSeparator();
	advanced->addAction(FORGET, [] {
		if (QMessageBox::question(This, FORGET, u8"このゲームから切断し、接続履歴と保存したフックを削除しますか？\n自動で保存した文章は残ります。",
			QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes) ForgetProcess();
	});
	advanced->addAction(RESTART_AS_ADMIN, RestartAsAdmin)->setEnabled(!IsRunningAsAdmin());
	advanced->addSeparator();
	advanced->addAction(u8"MojiChanについて", OpenAbout);
	connect(ui.updateButton, &QPushButton::clicked, this, OpenAbout);
	Updates::watch(this, [] {
		const auto& latest = Updates::latest();
		const bool available = latest.state == Updates::State::Available;
		if (available && ui.updateButton->isHidden()) QTimer::singleShot(200, ui.updateButton, [] { ui.updateButton->shine(); });
		ui.updateButton->setVisible(available);
		ui.updateButton->setToolTip(Updates::describe(latest));
	});

	connect(ui.processCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [] {
		selectedProcessId = ui.processCombo->currentData().toUInt();
		ViewThread(ui.sourceForGame());
	});
	auto choose = [](int index) {
		ui.remember(index);
		ViewThread(index);
	};
	ui.showSource = [](int index) { ViewThread(index); };
	connect(ui.recommendButton, &QPushButton::clicked, this, [choose] { choose(ui.recommendation()); });
	connect(ui.ttCombo, qOverload<int>(&QComboBox::activated), this, choose);
	connect(ui.textOutput, &QPlainTextEdit::customContextMenuRequested, this, OutputContextMenu);

	if (settings.contains(WINDOW) && QApplication::screenAt(settings.value(WINDOW).toRect().center())) setGeometry(settings.value(WINDOW).toRect());
	TextThread::filterRepetition = settings.value(KEY_FILTER_REPETITION, TextThread::filterRepetition.load()).toBool();
	autoAttach = settings.value(KEY_AUTO_ATTACH, autoAttach.load()).toBool();
	autoAttachSavedOnly = settings.value(KEY_ATTACH_SAVED_ONLY, autoAttachSavedOnly.load()).toBool();
	showSystemProcesses = settings.value(KEY_SHOW_SYSTEM_PROCESSES, showSystemProcesses.load()).toBool();
	TextThread::flushDelaySpacing = settings.value(KEY_FLUSH_DELAY_SPACING, TextThread::flushDelaySpacing.load()).toInt();
	TextThread::flushDelay = settings.value(KEY_FLUSH_DELAY, TextThread::flushDelay.load()).toInt();
	TextThread::maxBufferSize = settings.value(KEY_MAX_BUFFER_SIZE, TextThread::maxBufferSize.load()).toInt();
	TextThread::maxHistorySize = settings.value(KEY_MAX_HISTORY_SIZE, TextThread::maxHistorySize.load()).toInt();
	TextThread::limitStringLength = settings.value(KEY_LIMIT_STRING_LENGTH, TextThread::limitStringLength.load()).toInt();
	Host::defaultCodepage = settings.value(KEY_DEFAULT_CODEPAGE, Host::defaultCodepage.load()).toInt();

	Host::Start(ProcessConnected, ProcessDisconnected, ThreadAdded, ThreadRemoved, SentenceReceived);
	current = &Host::GetThread(Host::console);
	selectedHandle = current->handle;

	QTimer::singleShot(0, this, [] { ui.wordmark->play(); });
	const auto arguments = QCoreApplication::arguments();
	if (arguments.size() == 3 && arguments.at(1) == "--review-game")
	{
		const auto id = arguments.at(2).toUInt();
		if (id) QTimer::singleShot(0, this, [id] { AttachProcess(id); });
		// 確認用に開いた画面では、保存済みのゲームに自動接続しません。
		return;
	}

	for (const auto& target : GameTarget::fromCommandLine(GetCommandLineW()))
	{
		const auto games = GameTarget::find(target);
		for (const auto id : games) Host::InjectProcess(id);
		if (!games.empty()) continue;
		Host::AddConsoleOutput(CL_OPTIONS);
		ShowUsageInParentConsole();
	}

	// 対応版として開いた画面では、上で戻るため問い合わせません。
	Updates::start(*shared);
	std::thread([] { for (; ; Sleep(10000)) AttachSavedProcesses(); }).detach();
}

MainWindow::~MainWindow()
{
	ui.flushLog();
	DetachProcess(); //force detach process
	Settings().setValue(WINDOW, geometry());
	SetErrorMode(SEM_NOGPFAULTERRORBOX);
	ExitProcess(0);
}

// もう一方の版や二重起動から届いた依頼です。候補を表示するだけで、接続は利用者が確認してから行います。
bool MainWindow::nativeEvent(const QByteArray& type, void* message, long* result)
{
	const auto* request = static_cast<MSG*>(message);
	if (request->message != ReviewGameMessage()) return QMainWindow::nativeEvent(type, message, result);
	QTimer::singleShot(0, this, [this, id = static_cast<DWORD>(request->wParam)]
	{
		if (isMinimized()) showNormal();
		raise();
		activateWindow();
		if (!id) return;
		// 選択画面を開いたままなら閉じ、新しい候補で開き直します。
		if (auto* open = dynamic_cast<AttachProcessDialog*>(QApplication::activeModalWidget())) open->reject();
		AttachProcess(id);
	});
	return true;
}

void MainWindow::closeEvent(QCloseEvent*)
{
	QApplication::quit();
}
