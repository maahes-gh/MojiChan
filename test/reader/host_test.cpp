#include "host.h"
#include "defs.h"
#include "module.h"
#include "../../texthook/texthook.h"
#include <condition_variable>
#include <cstdio>

// 抽出用DLLがゲーム側で行う通信を、同じプロセスの中で再現します。
// ほかのプロセスへの接続やDLLの読み込みは行いません。

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return 1; } } while (false)

extern const wchar_t* TEXTHOOK_MISSING;

namespace
{
	std::mutex guard;
	std::condition_variable changed;
	int connected = 0, disconnected = 0, created = 0, destroyed = 0;
	std::vector<std::wstring> sentences, logs;

	template <typename T>
	bool waitUntil(T done, int seconds = 5)
	{
		std::unique_lock lock(guard);
		return changed.wait_for(lock, std::chrono::seconds(seconds), done);
	}

	void count(int& value)
	{
		std::scoped_lock lock(guard);
		++value;
		changed.notify_all();
	}

	void start()
	{
		TextThread::flushDelay = 40;
		Host::Start([](DWORD) { count(connected); }, [](DWORD) { count(disconnected); },
			[](TextThread& thread) { if (thread.tp.processId) count(created); },
			[](TextThread& thread) { if (thread.tp.processId) count(destroyed); },
			[](TextThread& thread, const std::wstring& text, uint64_t)
			{
				std::scoped_lock lock(guard);
				(thread.tp.processId ? sentences : logs).push_back(text);
				changed.notify_all();
			});
	}

	struct Game
	{
		AutoHandle<> host = INVALID_HANDLE_VALUE, hook = INVALID_HANDLE_VALUE;

		bool connect()
		{
			WinMutex connecting(CONNECTING_MUTEX, &allAccess);
			std::scoped_lock lock(connecting);
			AutoHandle<> available = CreateEventW(&allAccess, FALSE, FALSE, PIPE_AVAILABLE_EVENT);
			if (WaitForSingleObject(available, 3000) != WAIT_OBJECT_0) return false;
			host = CreateFileW(HOST_PIPE, GENERIC_READ | FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
			hook = CreateFileW(HOOK_PIPE, GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
			const DWORD id = GetCurrentProcessId();
			return host && hook && send(&id, sizeof(id));
		}

		bool send(const void* data, DWORD size)
		{
			DWORD written = 0;
			return WriteFile(hook, data, size, &written, nullptr) && written == size;
		}
	};
}

int main(int argc, char** argv)
{
	start();
	// もう一方の版を動かしている間に、誤って接続されないかを調べるための待機です。
	if (argc == 3 && std::string(argv[1]) == "--listen")
	{
		waitUntil([] { return connected > 0; }, std::stoi(argv[2]));
		std::printf("connections: %d\n", connected);
		std::fflush(stdout);
		ExitProcess(connected ? 1 : 0);
	}

	// 32ビット版からも64ビットのゲームを一覧に出せることが、一体版の前提です。
	BOOL wow = FALSE;
	IsWow64Process(GetCurrentProcess(), &wow);
	if (x64 || wow)
	{
		int visible = 0;
		for (const auto& [id, name] : GetAllProcesses()) visible += name && IsProcess64Bit(id);
		std::printf("visible 64-bit processes: %d\n", visible);
		CHECK(visible > 0);
	}

	AutoHandle<> section = CreateFileMappingW(INVALID_HANDLE_VALUE, &allAccess, PAGE_READWRITE, 0, HOOK_SECTION_SIZE,
		(ITH_SECTION_ + std::to_wstring(GetCurrentProcessId())).c_str());
	auto hooks = static_cast<TextHook*>(MapViewOfFile(section, FILE_MAP_ALL_ACCESS, 0, 0, HOOK_BUFFER_SIZE));
	CHECK(hooks);
	hooks[1].address = 0x1234;
	hooks[1].hp.type = USING_STRING;
	hooks[1].hp.codepage = SHIFT_JIS;
	strcpy_s(hooks[1].hp.name, "Synthetic");

	for (int round = 1; round <= 5; ++round)
	{
		{
			Game game;
			CHECK(game.connect());
			CHECK(waitUntil([&] { return connected == round; }));
			struct { ThreadParam tp; char text[12]; } packet{ { GetCurrentProcessId(), 0x1234, 1, 2 } };
			memcpy(packet.text, "\x91\x8b\x82\xf0\x8a\x4a\x82\xaf\x82\xbd\x81\x42", 12); // 窓を開けた。
			std::vector<char> bytes(sizeof(ThreadParam) + sizeof(packet.text));
			memcpy(bytes.data(), &packet.tp, sizeof(ThreadParam));
			memcpy(bytes.data() + sizeof(ThreadParam), packet.text, sizeof(packet.text));
			CHECK(game.send(bytes.data(), static_cast<DWORD>(bytes.size())));
			CHECK(waitUntil([&] { return sentences.size() == size_t(round); }));
			CHECK(sentences.back() == L"窓を開けた。");
			CHECK(created == round);
		}
		CHECK(waitUntil([&] { return disconnected == round && destroyed == round; }));
	}

	// DLLを同梱し忘れた場合は、原因が分かるメッセージを出します。IDの0番は接続できない値です。
	Host::InjectProcess(0);
	CHECK(waitUntil([] { return std::find(logs.begin(), logs.end(), TEXTHOOK_MISSING) != logs.end(); }));
	std::printf("OK\n");
	std::fflush(stdout);
	ExitProcess(0); // 受信待ちのスレッドは終了を待てません。
}
