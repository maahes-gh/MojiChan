#pragma once

#include <qt_windows.h>
#include <QHash>
#include <QIcon>
#include <QString>
#include <functional>
#include <vector>

// 選択画面に並べる、起動中のプログラム1件分の情報
struct ProcessInfo
{
	DWORD processId = 0;
	QString processName;
	QString windowTitle;
	bool is64Bit = false;
	bool isRenderer = false; // ブラウザーと同じ仕組みのゲームで、文章の表示を受け持つ子プログラム
	bool known = false; // 前に抽出元を選んだゲーム
	QString path;
};

// 起動中のプログラムを調べます。繰り返し呼んでも画面が止まらないよう、変わらない情報は使い回します。
class ProcessList
{
public:
	ProcessList(bool showSystem, std::function<bool(const QString&)> knows) : showSystem(showSystem), knows(std::move(knows)) {}
	// 前に読んだゲーム、手前にあるウィンドウの順に返します。
	std::vector<ProcessInfo> read();
	// 描画用のプログラムのうち、ゲームのものらしいか。一般のアプリの内部プログラムを一覧に混ぜないために使います。
	static bool isGameRenderer(const QString& path);
	// 読み込みに時間がかかるので、行を描くときに初めて読み、同じプログラムには使い回します。
	static QIcon iconFor(const QString& path);

private:
	bool showSystem;
	std::function<bool(const QString&)> knows;
	QHash<DWORD, ProcessInfo> cache;
};
