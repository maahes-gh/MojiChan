#include "host.h"
#include <condition_variable>
#include <cstdio>

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return 1; } } while (false)

namespace
{
	std::mutex guard;
	std::condition_variable ready;
	std::vector<std::wstring> received;
	uint64_t lastSequence = 0;
	std::atomic<int> conversionErrors{ 0 };

	bool waitFor(size_t count)
	{
		std::unique_lock lock(guard);
		return ready.wait_for(lock, std::chrono::seconds(3), [count] { return received.size() >= count; });
	}

	void record(TextThread& source, const std::wstring& sentence, uint64_t sequence)
	{
		std::scoped_lock lock(guard);
		if (source.storage.Acquire()->sequence != sequence || sequence <= lastSequence)
			++conversionErrors;
		lastSequence = sequence;
		received.push_back(sentence);
		ready.notify_all();
	}

	bool checkSplits(HookParam hp, std::string bytes, const std::wstring& expected)
	{
		received.clear();
		lastSequence = 0;
		TextThread source({}, hp);
		std::wstring combined;
		auto data = reinterpret_cast<BYTE*>(bytes.data());
		const int length = static_cast<int>(bytes.size());
		for (int split = 1; split < length; ++split)
		{
			source.Push(data, split);
			source.Push(data + split, length - split);
			combined += expected;
		}
		for (int i = 0; i < length; ++i) source.Push(data + i, 1);
		combined += expected;
		source.Start();
		const bool done = waitFor(1);
		source.Stop();
		return done && received.size() == 1 && received.front() == combined;
	}
}

// テストでは接続処理をリンクせず、文字変換のエラーだけを数えます。
void Host::AddConsoleOutput(std::wstring) { ++conversionErrors; }

int main()
{
	TextThread::Output = record;
	TextThread::flushDelay = 40;
	CHECK(TextThread::limitStringLength == 0);
	{
		TextThread source({}, {});
		source.Start();
		source.Push(L"窓を");
		source.Push(L"開けた。");
		CHECK(waitFor(1));
		source.Push(L"𠮷野🌟");
		CHECK(waitFor(2));
		const std::wstring longLine(1200, L'あ');
		source.Push(longLine.c_str());
		CHECK(waitFor(3));
		source.Stop();
		CHECK(received.size() == 3 && received[0] == L"窓を開けた。");
		CHECK(received[1] == L"𠮷野🌟" && received[2] == longLine);
		CHECK(source.storage.Copy().text == received[0] + L"\n" + received[1] + L"\n" + longLine + L"\n");
	}

	received.clear();
	lastSequence = 0;
	{
		HookParam hp{};
		hp.codepage = 932;
		hp.type = USING_STRING;
		TextThread source({}, hp);
		TextThread::flushDelaySpacing = 1;
		BYTE sjis[] = { 0x82, 0xa0, 0x82, 0xa2 };
		for (auto& byte : sjis) source.Push(&byte, 1);
		source.Start();
		CHECK(waitFor(1));
		source.Stop();
		CHECK(received.size() == 1 && received[0] == L"あ い");
		TextThread::flushDelaySpacing = 0;
	}

	received.clear();
	lastSequence = 0;
	{
		// 途切れた1バイトは、時間が空いた後の文につなげません。
		HookParam hp{};
		hp.codepage = 932;
		hp.type = USING_STRING;
		TextThread source({}, hp);
		source.Start();
		BYTE cut[] = { 0x82, 0xa0, 0x82 }, next[] = { 0x82, 0xa2, 0x82, 0xa4 };
		source.Push(cut, sizeof(cut));
		CHECK(waitFor(1));
		Sleep(200);
		source.Push(next, sizeof(next));
		CHECK(waitFor(2));
		source.Stop();
		CHECK(received[0] == L"あ" && received[1] == L"いう");
	}

	{
		HookParam hp{};
		hp.type = USING_STRING;
		hp.codepage = 932;
		// 「ぁ」の2バイト目も先頭バイトになり得る値です。
		CHECK(checkSplits(hp, "A\x82\x9f\x82\xa2\x82\xa4!", L"Aぁいう!"));
		hp.type = USING_STRING | USING_UTF8;
		const std::wstring expected = L"Aあé𠮷🌟!";
		CHECK(checkSplits(hp, u8"Aあé𠮷🌟!", expected));
		hp.type = USING_STRING | USING_UNICODE;
		CHECK(checkSplits(hp, std::string(reinterpret_cast<const char*>(expected.data()),
			expected.size() * sizeof(wchar_t)), expected));
	}

	received.clear();
	lastSequence = 0;
	{
		TextThread source({}, {});
		source.Start();
		for (int i = 0; i < 1000; ++i) source.AddSentence(std::to_wstring(i));
		CHECK(waitFor(1000));
		source.AddSentence(L"はい");
		source.AddSentence(L"はい");
		CHECK(waitFor(1002));
		source.Stop();
		CHECK(received.size() == 1002);
		for (int i = 0; i < 1000; ++i) CHECK(received[i] == std::to_wstring(i));
		CHECK(received[1000] == received[1001] && received[1000] == L"はい");
	}

	received.clear();
	lastSequence = 0;
	{
		TextThread source({}, {});
		TextThread::maxHistorySize = 3;
		source.Start();
		source.AddSentence(L"𠮷野");
		CHECK(waitFor(1));
		source.Stop();
		CHECK(source.storage.Copy().text == L"野\n");
	}

	received.clear();
	lastSequence = 0;
	{
		TextThread source({}, {});
		TextThread::flushDelay = 5000;
		source.Start();
		source.Push(L"未確定");
		source.AddSentence(L"すぐ表示");
		CHECK(waitFor(1));
		source.Stop();
		source.Stop();
		CHECK(received.size() == 1 && received[0] == L"すぐ表示");
	}
	received.clear();
	lastSequence = 0;
	{
		HookParam hp{};
		hp.type = USING_UNICODE | FULL_STRING;
		TextThread source({}, hp);
		TextThread::flushDelay = 0;
		TextThread::maxHistorySize = 100;
		source.Start();
		std::wstring line = L"次のページへ\n";
		source.Push(reinterpret_cast<BYTE*>(line.data()), static_cast<int>(line.size() * sizeof(wchar_t)));
		CHECK(waitFor(1));
		source.Stop();
		CHECK(received.size() == 1 && received.front() == line);
	}
	CHECK(conversionErrors == 0);
	return 0;
}
