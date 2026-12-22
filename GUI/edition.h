#pragma once

#include <QDir>
#include <QFile>
#include <QFileInfo>

// 単体版と一体版の保存先を区別します。外部から実行先の指定は受け付けません。
struct Edition
{
	QString preferences;
	QString companion;

	static Edition locate(const QString& applicationDir, bool is64)
	{
		const QDir here(applicationDir);
		const Edition standalone{ here.filePath("MojiChan.ini"), {} };
		QDir root = here;
		if (is64)
		{
			if (root.dirName() != "x64" || !root.cdUp() || root.dirName() != "runtime" || !root.cdUp())
				return standalone;
		}
		QFile marker(root.filePath("MojiChan.bundle"));
		if (!marker.open(QIODevice::ReadOnly | QIODevice::Text) || marker.read(32) != "MojiChan-GUI-1\n")
			return standalone;
		const auto other = root.filePath(is64 ? "MojiChan.exe" : "runtime/x64/MojiChan.exe");
		const auto target = QFileInfo(other);
		// ドライブの直下に置いた場合も含め、リンクで別の場所を指していないか確かめます。
		const auto expected = QDir(root.canonicalPath()).filePath(is64 ? "MojiChan.exe" : "runtime/x64/MojiChan.exe");
		const bool inside = target.canonicalFilePath().compare(expected, Qt::CaseInsensitive) == 0;
		return { root.filePath("MojiChan.ini"), inside && target.isFile() && !target.isSymLink() ? other : QString() };
	}
};
