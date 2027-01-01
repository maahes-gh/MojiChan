#pragma once
#include <QString>
#include <QVersionNumber>
#include <functional>

class QSettings;
class QObject;

// 新しい版があるかをGitHubに問い合わせます。送るのはアプリ名だけです。
// ダウンロードはブラウザーに任せ、アプリの中ではファイルを受け取りません。
namespace Updates
{
	enum class State { Unchecked, Checking, Current, Available, NotPublished, Failed };
	struct Result
	{
		State state = State::Unchecked;
		QString version, page; // 新しい版の番号と、配布ページ
	};
	const QString home = "https://github.com/maahes-gh/MojiChan";

	// 応答から版の番号を読み取り、今の版と比べます。通信しないのでテストできます。
	Result read(const QByteArray& response, const QVersionNumber& current);
	const Result& latest();
	QString describe(const Result& result);
	// 問い合わせ中に続けて呼んでも1回だけです。結果が変わるたびに、watchで渡した処理を呼びます。
	void check();
	// watcherが消えると、通知も止まります。
	void watch(QObject* watcher, std::function<void()> changed);

	bool automatic(const QSettings& settings);
	// 起動時に呼びます。初めて使うときは問い合わせず、次の起動から1度だけ確かめます。
	void start(QSettings& settings);
}
