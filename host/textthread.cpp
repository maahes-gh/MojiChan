#include "textthread.h"
#include "host.h"

extern const wchar_t* INVALID_CODEPAGE;

// return true if repetition found (see https://github.com/Artikash/Textractor/issues/40)
static bool RemoveRepetition(std::wstring& text)
{
	wchar_t* end = text.data() + text.size();
	for (int length = text.size() / 3; length > 6; --length)
		if (memcmp(end - length * 3, end - length * 2, length * sizeof(wchar_t)) == 0 && memcmp(end - length * 3, end - length * 1, length * sizeof(wchar_t)) == 0)
			return RemoveRepetition(text = std::wstring(end - length, length)), true;
	return false;
}

TextThread::TextThread(ThreadParam tp, HookParam hp, std::optional<std::wstring> name) :
	handle(threadCounter++),
	name(name.value_or(StringToWideString(hp.name))),
	tp(tp),
	hp(hp)
{}

void TextThread::Start()
{
	std::scoped_lock lock(bufferMutex);
	if (timer) return;
	timer = CreateThreadpoolTimer([](PTP_CALLBACK_INSTANCE, void* context, PTP_TIMER)
	{
		static_cast<TextThread*>(context)->Flush();
	}, this, nullptr);
	ScheduleLocked();
}

void TextThread::Stop()
{
	PTP_TIMER stopped;
	{
		std::scoped_lock lock(bufferMutex);
		stopped = timer;
		timer = nullptr;
		nextWake = 0;
	}
	if (!stopped) return;
	// 終了を待つ間も、処理中のコールバックはロックを取れるようにします。
	SetThreadpoolTimer(stopped, nullptr, 0, 0);
	WaitForThreadpoolTimerCallbacks(stopped, TRUE);
	CloseThreadpoolTimer(stopped);
}

// bufferMutexを取った状態で呼びます。入力がなければ次回の予約は不要です。
void TextThread::ScheduleLocked()
{
	if (!timer || flushing || (buffer.empty() && queuedSentences.empty())) return;
	const auto now = GetTickCount64();
	const auto deadline = lastPushTime + (std::max)(0, flushDelay.load());
	const auto due = !queuedSentences.empty() || buffer.size() > maxBufferSize.load() || deadline <= now
		? now + 1 : deadline;
	if (nextWake && nextWake <= due) return;
	nextWake = due;
	// Windowsの相対時間は100ナノ秒単位の負数です。
	LARGE_INTEGER delay;
	delay.QuadPart = -static_cast<LONGLONG>(due - now) * 10000;
	FILETIME time{ delay.LowPart, static_cast<DWORD>(delay.HighPart) };
	SetThreadpoolTimer(timer, &time, 0, 0);
}

void TextThread::AddSentence(std::wstring sentence)
{
	std::scoped_lock lock(bufferMutex);
	queuedSentences.emplace_back(std::move(sentence));
	ScheduleLocked();
}

// 末尾で途切れた文字は、残りが届いてからまとめて変換します。
static int IncompleteBytes(const BYTE* data, int length, UINT codepage, bool utf16)
{
	if (utf16)
	{
		const int end = length & ~1;
		if (end >= 2 && IS_HIGH_SURROGATE(data[end - 2] | (data[end - 1] << 8))) return length - end + 2;
		return length - end;
	}
	if (codepage == CP_UTF8)
	{
		int i = length - 1;
		while (i > 0 && length - i < 4 && (data[i] & 0xc0) == 0x80) --i;
		const BYTE first = data[i];
		if (first < 0xc2 || first > 0xf4) return 0;
		const int required = first < 0xe0 ? 2 : first < 0xf0 ? 3 : 4;
		return length - i < required ? length - i : 0;
	}
	// Shift-JISでは2バイト目が先頭バイトと同じ値になることがあります。
	// 末尾から先頭バイトになり得る値を数え、奇数個なら最後の1バイトが未確定です。
	int i = length;
	while (i > 0 && IsDBCSLeadByteEx(codepage, data[i - 1])) --i;
	return (length - i) % 2;
}

void TextThread::Push(BYTE* data, int length)
{
	if (length <= 0) return;
	std::scoped_lock lock(bufferMutex);

	const bool utf16 = (hp.type & USING_UNICODE) != 0;
	const UINT codepage = utf16 ? 1200 : (hp.type & USING_UTF8) ? CP_UTF8 :
		hp.codepage ? hp.codepage : Host::defaultCodepage.load();
	std::string bytes;
	if (!(hp.type & HEX_DUMP))
	{
		// 1文字の残りはすぐに届きます。時間が空いた分は途切れた文字とみなし、次の文につなげません。
		const auto now = GetTickCount64();
		if (now - fragmentTime > static_cast<DWORD64>((std::max)(100, flushDelay.load()))) fragmentSize = 0;
		if (fragmentSize && fragmentCodepage == codepage)
		{
			bytes.assign(reinterpret_cast<const char*>(fragment), fragmentSize);
			bytes.append(reinterpret_cast<const char*>(data), length);
			data = reinterpret_cast<BYTE*>(bytes.data());
			length += fragmentSize;
		}
		fragmentSize = IncompleteBytes(data, length, codepage, utf16);
		if (fragmentSize)
		{
			length -= fragmentSize;
			fragmentCodepage = codepage;
			fragmentTime = now;
			memcpy(fragment, data + length, fragmentSize);
			if (!length) return;
		}
	}

	const int spacing = flushDelaySpacing.load();
	if (spacing && !buffer.empty() && (hp.type & (USING_STRING)))
	{
		if (spacing == 1) buffer.push_back(L' ');
		else if (spacing == 2) buffer.push_back(L'\n');
	}
	if (hp.type & HEX_DUMP)
	{
		for (int i = 0; i < length; i += 2)
		{
			const unsigned value = data[i] | (i + 1 < length ? data[i + 1] << 8 : 0);
			buffer.append(FormatString(L"%04X ", value));
		}
	}
	else if (utf16)
	{
		const size_t offset = buffer.size();
		buffer.resize(offset + length / sizeof(wchar_t));
		memcpy(buffer.data() + offset, data, length);
	}
	else
	{
		if (bytes.empty()) bytes.assign(reinterpret_cast<const char*>(data), length);
		else bytes.resize(length);
		if (auto converted = StringToWideString(bytes, codepage)) buffer.append(*converted);
		else Host::AddConsoleOutput(INVALID_CODEPAGE);
	}
	if (!fragmentSize && (hp.type & FULL_STRING) && !buffer.empty() && buffer.back() != L'\n') buffer.push_back(L'\n');
	lastPushTime = GetTickCount64();

	if (filterRepetition)
	{
		if (std::all_of(buffer.begin(), buffer.end(), [&](wchar_t ch) { return repeatingChars.find(ch) != repeatingChars.end(); })) buffer.clear();
		if (RemoveRepetition(buffer)) // sentence repetition detected, which means the entire sentence has already been received
		{
			repeatingChars = std::unordered_set(buffer.begin(), buffer.end());
			queuedSentences.emplace_back(std::move(buffer));
			buffer.clear();
		}
	}

	if (!fragmentSize && !buffer.empty() && flushDelay == 0 && (hp.type & FULL_STRING))
	{
		queuedSentences.emplace_back(std::move(buffer));
		buffer.clear();
	}
	ScheduleLocked();
}

void TextThread::Push(const wchar_t* data)
{
	std::scoped_lock lock(bufferMutex);
	lastPushTime = GetTickCount64();
	buffer += data;
	ScheduleLocked();
}

void TextThread::Flush()
{
	std::vector<std::wstring> sentences;
	{
		std::scoped_lock lock(bufferMutex);
		if (!timer || flushing) return;
		flushing = true;
		nextWake = 0;
		queuedSentences.swap(sentences);
		if (!buffer.empty() && (buffer.size() > maxBufferSize.load() ||
			GetTickCount64() >= lastPushTime + (std::max)(0, flushDelay.load())))
		{
			const int limit = limitStringLength.load();
			if (limit <= 0 || buffer.size() < limit) sentences.emplace_back(std::move(buffer));
			buffer.clear();
		}
	}

	for (auto& sentence : sentences)
	{
		sentence.erase(std::remove(sentence.begin(), sentence.end(), 0), sentence.end());
		if (sentence.empty()) continue;
		uint64_t sequence;
		{
			auto history = storage.Acquire();
			auto& text = history->text;
			text.append(sentence);
			history->sequence += sentence.size();
			if (text.back() != L'\n')
			{
				text.push_back(L'\n');
				++history->sequence;
			}
			const auto limit = static_cast<size_t>((std::max)(0, maxHistorySize.load()));
			if (text.size() > limit)
			{
				// 古い文を消すと残りをすべて前に詰めるので、1文ごとではなく、上限の8分の1ずつまとめて消します。
				size_t cut = text.size() - limit + limit / 8;
				if (cut < text.size() && IS_LOW_SURROGATE(text.at(cut))) ++cut;
				text.erase(0, cut);
			}
			sequence = history->sequence;
		}
		// 履歴を先に確定し、画面側で読み込み済みの通知を見分けられるようにします。
		Output(*this, sentence, sequence);
	}

	std::scoped_lock lock(bufferMutex);
	flushing = false;
	ScheduleLocked();
}
