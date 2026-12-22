#include <windows.h>
#include <cstdio>
#include <cstdlib>

// 接続テストで「ゲーム役」をする小さなプログラムです。
// 架空の文を一定の間隔でWindowsの描画関数に渡します。通信やファイルの読み書きは行いません。
// 引数: 動作する秒数(既定は30秒)。時間が過ぎると自分で終了します。

int main(int argc, char** argv)
{
	SetConsoleOutputCP(CP_UTF8);
	const int seconds = argc > 1 ? std::atoi(argv[1]) : 30;
	const wchar_t* const wide[] = { L"「今夜は、星がよく見えるね。」", L"千春は窓を開けて、夜空を見上げた。", L"「明日も、ここで会おう。」" };
	// Shift-JISの「古い駅に、雨が降っていた。」です。
	const char legacy[] = "\x8c\xc3\x82\xa2\x89\x77\x82\xc9\x81\x41\x89\x4a\x82\xaa\x8d\x7e\x82\xc1\x82\xc4\x82\xa2\x82\xbd\x81\x42";
	HDC screen = CreateCompatibleDC(nullptr);
	std::printf("%lu\n", GetCurrentProcessId());
	std::fflush(stdout);
	const auto end = GetTickCount64() + seconds * 1000ull;
	for (int i = 0; GetTickCount64() < end; ++i)
	{
		const auto* text = wide[i % 3];
		TextOutW(screen, 0, 0, text, lstrlenW(text));
		TextOutA(screen, 0, 0, legacy, static_cast<int>(sizeof(legacy) - 1));
		Sleep(700);
	}
	DeleteDC(screen);
	return 0;
}
