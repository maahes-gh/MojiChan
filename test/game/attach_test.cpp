#include "host.h"
#include "defs.h"
#include "module.h"
#include <condition_variable>
#include <cstdio>
#include <algorithm>

// SampleGameを自分で起動し、texthook.dllの読み込み、文章の受信、切断までを確認します。
// 接続する相手はここで起動したSampleGameだけです。
// 引数: SampleGame.exeの場所、もう一方の版のSampleGame.exeの場所(省略可)

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return false; } } while (false)

extern const wchar_t* NEED_32_BIT;
extern const wchar_t* NEED_64_BIT;

namespace
{
	std::mutex guard;
	std::condition_variable changed;
	std::vector<DWORD> connected, disconnected;
	std::vector<std::wstring> sentences, logs;

	template <typename T>
	bool waitUntil(T done, int seconds = 10)
	{
		std::unique_lock lock(guard);
		return changed.wait_for(lock, std::chrono::seconds(seconds), done);
	}

	bool received(const wchar_t* text)
	{
		return waitUntil([text] { return std::any_of(sentences.begin(), sentences.end(), [text](const auto& line) { return line == text; }); });
	}

	struct Child
	{
		PROCESS_INFORMATION info = {};
		HANDLE job = CreateJobObjectW(nullptr, nullptr);

		// テストが途中で失敗しても、起動したプログラムを残しません。
		Child(std::wstring path, int seconds)
		{
			JOBOBJECT_EXTENDED_LIMIT_INFORMATION limit = {};
			limit.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
			SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limit, sizeof(limit));
			std::wstring command = L"\"" + path + L"\" " + std::to_wstring(seconds);
			// 抽出の対象に環境変数も入るため、個人の設定を子プロセスに渡しません。
			wchar_t windows[MAX_PATH] = {};
			GetWindowsDirectoryW(windows, MAX_PATH);
			std::wstring environment = std::wstring(L"SystemRoot=") + windows + L'\0';
			STARTUPINFOW startup = { sizeof(startup) };
			if (CreateProcessW(path.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED | CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT, environment.data(), nullptr, &startup, &info))
			{
				AssignProcessToJobObject(job, info.hProcess);
				ResumeThread(info.hThread);
				Sleep(500);
			}
		}

		~Child()
		{
			CloseHandle(info.hThread);
			CloseHandle(info.hProcess);
			CloseHandle(job);
		}
	};

	bool attach(const wchar_t* path)
	{
		Child game(path, 14);
		const DWORD id = game.info.dwProcessId;
		CHECK(id);
		for (size_t round = 1; round <= 2; ++round)
		{
			{
				std::scoped_lock lock(guard);
				sentences.clear();
			}
			Host::InjectProcess(id);
			CHECK(waitUntil([&] { return connected.size() == round && connected.back() == id; }));
			CHECK(received(L"「今夜は、星がよく見えるね。」"));
			CHECK(received(L"千春は窓を開けて、夜空を見上げた。"));
			CHECK(received(L"古い駅に、雨が降っていた。"));
			std::printf("round %zu: %zu sentences\n", round, sentences.size());
			Host::DetachProcess(id);
			CHECK(waitUntil([&] { return disconnected.size() == round; }));
			// 切断後もゲームは動き続けます。DLLが外れてから、もう一度接続します。
			CHECK(WaitForSingleObject(game.info.hProcess, 1000) == WAIT_TIMEOUT);
		}
		DWORD code = STILL_ACTIVE;
		CHECK(WaitForSingleObject(game.info.hProcess, 20000) == WAIT_OBJECT_0);
		CHECK(GetExitCodeProcess(game.info.hProcess, &code) && code == 0);
		return true;
	}

	bool refuse(const wchar_t* path)
	{
		Child game(path, 3);
		CHECK(game.info.dwProcessId);
		Host::InjectProcess(game.info.dwProcessId);
		const std::wstring expected = x64 ? NEED_32_BIT : NEED_64_BIT;
		CHECK(waitUntil([&] { return std::find(logs.begin(), logs.end(), expected) != logs.end(); }));
		return true;
	}
}

int wmain(int argc, wchar_t** argv)
{
	SetConsoleOutputCP(CP_UTF8);
	if (argc < 2) return 2;
	TextThread::flushDelay = 100;
	Host::Start(
		[](DWORD id) { std::scoped_lock lock(guard); connected.push_back(id); changed.notify_all(); },
		[](DWORD id) { std::scoped_lock lock(guard); disconnected.push_back(id); changed.notify_all(); },
		[](TextThread&) {}, [](TextThread&) {},
		[](TextThread& thread, const std::wstring& text, uint64_t)
		{
			std::scoped_lock lock(guard);
			(thread.tp.processId ? sentences : logs).push_back(text);
			changed.notify_all();
		});
	const bool ok = attach(argv[1]) && (argc < 3 || refuse(argv[2]));
	std::scoped_lock lock(guard);
	if (!ok) for (const auto& line : logs) std::printf("log: %s\n", WideStringToString(line).c_str());
	std::printf(ok ? "OK\n" : "FAILED\n");
	std::fflush(stdout);
	ExitProcess(ok ? 0 : 1);
}
