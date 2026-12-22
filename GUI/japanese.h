#pragma once

#include <QCoreApplication>
#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>

// Qt標準ダイアログの文言だけを読み込みます。
inline bool InstallJapaneseUi(QTranslator& translator)
{
	QLocale::setDefault(QLocale(QLocale::Japanese, QLocale::Japan));
	const auto directory = QCoreApplication::applicationDirPath() + "/translations";
	if (!translator.load("qtbase_ja.qm", directory) &&
		!translator.load("qtbase_ja.qm", QLibraryInfo::location(QLibraryInfo::TranslationsPath))) return false;
	return QCoreApplication::installTranslator(&translator);
}
