#include "gamelog.h"
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>

QString GameLog::fileFor(const QString& folder, const QString& gamePath)
{
	const auto place = QDir::cleanPath(QDir::fromNativeSeparators(gamePath)).toCaseFolded();
	const auto mark = QCryptographicHash::hash(place.toUtf8(), QCryptographicHash::Sha1).toHex().left(8);
	return QDir(folder).filePath(QFileInfo(gamePath).completeBaseName() + '-' + QString::fromLatin1(mark) + ".txt");
}

void GameLog::add(const QString& file, const QString& text)
{
	if (!file.isEmpty() && !text.isEmpty()) pending[file] += text.toUtf8();
}

QString GameLog::flush()
{
	QString error;
	for (auto it = pending.begin(); it != pending.end();)
	{
		QDir().mkpath(QFileInfo(it.key()).absolutePath());
		QFile file(it.key());
		const bool opened = file.open(QIODevice::ReadWrite | QIODevice::Unbuffered);
		const auto end = file.size();
		if (opened && file.seek(end) && file.write(it.value()) == it.value().size())
		{
			it = pending.erase(it);
			continue;
		}
		error = file.errorString();
		// QFile側に書き残しを溜めない設定で開いています。途中まで書けた分を戻し、次に書いたときの重複を防ぎます。
		if (opened) file.resize(end);
		++it;
	}
	return error;
}
