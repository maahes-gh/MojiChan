#include "mainwindow.h"
#include "module.h"
#include "japanese.h"
#include "handoff.h"
#include "gametarget.h"
#include "controls.h"

namespace
{
	// 開いている画面に確認を頼むゲームを返します。指定がなければ0です。
	DWORD GameToReview(int argc, char** argv)
	{
		if (argc == 3 && !qstrcmp(argv[1], "--review-game")) return QByteArray(argv[2]).toUInt();
		const auto targets = GameTarget::fromCommandLine(GetCommandLineW());
		if (targets.empty()) return 0;
		const auto games = GameTarget::find(targets.front());
		for (const auto id : games) if (IsProcess64Bit(id) == x64) return id;
		// 見つからないときも選択画面を開き、起動しているか確かめるよう案内します。
		return games.empty() ? MAXDWORD : games.front();
	}
}

int main(int argc, char *argv[])
{
	QDir::setCurrent(QFileInfo(S(GetModuleFilename().value())).absolutePath());

	// 二重に起動したときは、開いている画面を前に出します。管理者としての再起動だけは新しく開きます。
	const bool restarted = argc > 1 && !qstrcmp(argv[1], "--restarted");
	if (!restarted && ShowExistingWindow(x64, GameToReview(argc, argv))) return 0;

	QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
	QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
	QApplication app(argc, argv);
	app.setApplicationName("MojiChan");
	app.setStyle("Fusion");
	QTranslator japanese;
	InstallJapaneseUi(japanese);
	app.setFont(QFont("Yu Gothic UI", 11));
	Scene::install();
	return MainWindow().show(), app.exec();
}
