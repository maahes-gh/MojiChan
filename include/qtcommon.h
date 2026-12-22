#pragma once

#include <QString>
#include <QVector>
#include <QHash>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QSettings>
#include <QMainWindow>
#include <QDialog>
#include <QApplication>
#include <QLayout>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QCheckBox>
#include <QSpinBox>
#include <QListWidget>
#include <QMessageBox>
#include <QInputDialog>

static thread_local bool ok;

constexpr auto CONFIG_FILE = u8"MojiChan.ini";
constexpr auto WINDOW = u8"Window";

struct Settings : QSettings
{
	Settings(QObject* parent = nullptr) : QSettings(CONFIG_FILE, QSettings::IniFormat, parent) {}
};
struct QTextFile : QFile { QTextFile(QString name, QIODevice::OpenMode mode) : QFile(name) { open(mode | QIODevice::Text); } };
inline std::wstring S(const QString& s) { return { s.toStdWString() }; }
inline QString S(const std::string& s) { return QString::fromStdString(s); }
inline QString S(const std::wstring& s) { return QString::fromStdWString(s); }
// 𠮷などの2文字分の領域を使う文字は残し、片方しかない場合だけ置き換える。
inline void sanitize(QString& s)
{
	for (int i = 0; i < s.size(); ++i)
	{
		if (!s.at(i).isSurrogate()) continue;
		if (s.at(i).isHighSurrogate() && i + 1 < s.size() && s.at(i + 1).isLowSurrogate()) ++i;
		else s[i] = QChar::ReplacementCharacter;
	}
}
inline QString sanitize(QString&& s) { sanitize(s); return std::move(s); }
