#include "updates.h"
#include "version.h"
#include <QApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSettings>
#include <QPointer>
#include <QTimer>
#include <algorithm>
#include <memory>
#include <thread>
#include <vector>
#include <qt_windows.h>
#include <winhttp.h>

namespace
{
	Updates::Result result;
	std::vector<std::pair<QPointer<QObject>, std::function<void()>>> watchers;

	void publish(Updates::Result next)
	{
		result = std::move(next);
		const auto current = watchers; // 通知先が画面を開き、一覧を増やすことがあります。
		for (const auto& [watcher, changed] : current) if (watcher) changed();
	}

	struct Closer { using pointer = HINTERNET; void operator()(HINTERNET handle) { WinHttpCloseHandle(handle); } };
	using Handle = std::unique_ptr<void, Closer>;

	struct Response { DWORD status = 0; QByteArray body; };

	// Windowsに付属する通信機能を使います。通信用のDLLを増やさずに、証明書の確認まで任せられます。
	Response ask()
	{
		constexpr int limit = 1 << 20, wait = 5000;
		Response response;
		const Handle session(WinHttpOpen(L"MojiChan", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0));
		if (!session || !WinHttpSetTimeouts(session.get(), wait, wait, wait, wait)) return response;
		const Handle server(WinHttpConnect(session.get(), L"api.github.com", INTERNET_DEFAULT_HTTPS_PORT, 0));
		if (!server) return response;
		const Handle request(WinHttpOpenRequest(server.get(), L"GET", L"/repos/maahes-gh/MojiChan/releases/latest",
			nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE));
		if (!request) return response;
		DWORD off = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_AUTHENTICATION;
		if (!WinHttpSetOption(request.get(), WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof(off))) return response;
		if (!WinHttpSendRequest(request.get(), L"Accept: application/vnd.github+json", DWORD(-1), nullptr, 0, 0, 0)
			|| !WinHttpReceiveResponse(request.get(), nullptr)) return response;
		DWORD status = 0, size = sizeof(status);
		if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &size, nullptr)) return response;
		// 応答が少しずつ続いても、全体で10秒を超えたらやめます。
		const auto end = GetTickCount64() + 2 * wait;
		char buffer[8192];
		for (DWORD read = 0;;)
		{
			if (!WinHttpReadData(request.get(), buffer, sizeof(buffer), &read) || GetTickCount64() > end) return {};
			if (!read) break;
			response.body.append(buffer, int(read));
			if (response.body.size() > limit) return {};
		}
		response.status = status;
		return response;
	}
}

Updates::Result Updates::read(const QByteArray& response, const QVersionNumber& current)
{
	const auto release = QJsonDocument::fromJson(response).object();
	const auto tag = release.value("tag_name").toString();
	static const QRegularExpression plain(R"(\Av?([0-9]{1,6}(?:\.[0-9]{1,6}){1,3})\z)");
	const auto match = plain.match(tag);
	if (!match.hasMatch() || release.value("draft").toBool() || release.value("prerelease").toBool()) return { State::Failed };
	const auto version = match.captured(1);
	if (QVersionNumber::fromString(version).normalized() <= current.normalized()) return { State::Current };
	// 応答から使うのは版の番号だけです。開く場所は、必ず自分のリポジトリにします。
	return { State::Available, version, home + "/releases/tag/" + tag };
}

const Updates::Result& Updates::latest() { return result; }

QString Updates::describe(const Result& result)
{
	switch (result.state)
	{
	case State::Checking: return u8"更新を確認しています…";
	case State::Current: return u8"最新のバージョンです。";
	case State::Available: return QString(u8"バージョン%1が公開されています。").arg(result.version);
	case State::NotPublished: return u8"公開中のバージョンが見つかりません。";
	case State::Failed: return u8"確認できませんでした。時間をおいてお試しください。";
	default: return u8"まだ更新を確認していません。";
	}
}

void Updates::watch(QObject* watcher, std::function<void()> changed)
{
	watchers.erase(std::remove_if(watchers.begin(), watchers.end(), [](const auto& entry) { return !entry.first; }), watchers.end());
	watchers.emplace_back(watcher, std::move(changed));
}

void Updates::check()
{
	if (result.state == State::Checking) return;
	publish({ State::Checking });
	std::thread([] {
		const auto response = ask();
		auto next = response.status == 404 ? Result{ State::NotPublished } : response.status != 200 ? Result{ State::Failed }
			: read(response.body, QVersionNumber::fromString(MOJICHAN_VERSION));
		QMetaObject::invokeMethod(qApp, [next = std::move(next)] { publish(next); });
	}).detach();
}

bool Updates::automatic(const QSettings& settings) { return settings.value("Check updates", true).toBool(); }

void Updates::start(QSettings& settings)
{
	if (!settings.value("First run done", false).toBool()) return settings.setValue("First run done", true);
	// 起動の直後は画面の表示を優先します。
	if (automatic(settings)) QTimer::singleShot(1500, qApp, [] { check(); });
}
