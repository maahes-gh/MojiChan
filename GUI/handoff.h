#pragma once

#include <qt_windows.h>
#include <QString>

// すでに開いている画面を探し、選んだゲームの確認を頼みます。
// 同じ版の画面が2つあると、ゲームがどちらに文章を送るか決められないためです。
inline QString MainWindowTitle(bool is64)
{
	return is64 ? u8"MojiChan  64ビット" : u8"MojiChan  32ビット";
}

inline UINT ReviewGameMessage()
{
	static const UINT message = RegisterWindowMessageW(L"MojiChan.ReviewGame");
	return message;
}

// processが0のときは画面を前に出すだけです。画面がないか応答しなければfalseを返します。
inline bool ShowExistingWindow(bool is64, DWORD process)
{
	const auto title = MainWindowTitle(is64).toStdWString();
	const HWND window = FindWindowW(L"Qt5QWindowIcon", title.c_str());
	if (!window || IsHungAppWindow(window)) return false;
	DWORD owner = 0;
	GetWindowThreadProcessId(window, &owner);
	if (!owner || owner == GetCurrentProcessId()) return false;
	AllowSetForegroundWindow(owner);
	return PostMessageW(window, ReviewGameMessage(), process, 0) != FALSE;
}
