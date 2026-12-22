#pragma once
#include <QHash>
#include <QString>

// 読んだ文章をゲームごとのテキストファイルに書き足します。画面がなくてもテストできます。
class GameLog
{
public:
	// 同じ名前の別のゲームと混ざらないように、場所から求めた8文字を付けます。
	static QString fileFor(const QString& folder, const QString& gamePath);
	void add(const QString& file, const QString& text);
	// 溜めた文章を書き込みます。失敗した分は次の書き込みまで残し、理由を返します。
	QString flush();

private:
	QHash<QString, QByteArray> pending;
};
