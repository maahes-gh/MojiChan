#pragma once

#include "types.h"

class TextThread
{
public:
	using OutputCallback = void(*)(TextThread&, const std::wstring&, uint64_t);
	inline static OutputCallback Output;

	inline static std::atomic<bool> filterRepetition{ false };
	inline static std::atomic<int> flushDelaySpacing{ 0 };
	inline static std::atomic<int> flushDelay{ 500 };
	inline static std::atomic<int> maxBufferSize{ 3000 };
	inline static std::atomic<int> limitStringLength{ 0 };
	inline static std::atomic<int> maxHistorySize{ 10'000'000 };

	TextThread(ThreadParam tp, HookParam hp, std::optional<std::wstring> name = {});

	~TextThread() { Stop(); }
	void Start();
	void Stop();
	void AddSentence(std::wstring sentence);
	void Push(BYTE* data, int length);
	void Push(const wchar_t* data);

	struct History
	{
		std::wstring text;
		uint64_t sequence = 0; // これまでに追加した文字数。履歴を消しても減りません。
	};
	Synchronized<History> storage;
	const int64_t handle;
	const std::wstring name;
	const ThreadParam tp;
	const HookParam hp;

private:
	inline static std::atomic<int64_t> threadCounter{ 0 };
	void ScheduleLocked();

	void Flush();

	std::wstring buffer;
	// 1文字のうち、次の入力を待つ部分だけを保持します。
	BYTE fragment[3]{};
	int fragmentSize = 0;
	UINT fragmentCodepage = 0;
	DWORD64 fragmentTime = 0;
	std::unordered_set<wchar_t> repeatingChars;
	std::mutex bufferMutex;
	DWORD64 lastPushTime = 0;
	std::vector<std::wstring> queuedSentences;
	PTP_TIMER timer = nullptr;
	ULONGLONG nextWake = 0;
	bool flushing = false;
};
