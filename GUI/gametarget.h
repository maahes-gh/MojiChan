#pragma once

#include <qt_windows.h>
#include <string>
#include <vector>

// 起動時の「-p」で指定されたゲームを扱います。プロセスIDか、実行ファイル名で指定できます。
namespace GameTarget
{
	// コマンドラインから「-p」の後ろだけを順に取り出します。ゲームの指定がない「-p」は空文字で返します。
	std::vector<std::wstring> fromCommandLine(const wchar_t* commandLine);
	// 当てはまる起動中のゲームを返します。IDで指定されたときは、起動中かどうかを確かめずに返します。
	std::vector<DWORD> find(const std::wstring& target);
	bool matchesPath(const std::wstring& processPath, const std::wstring& target);
}
