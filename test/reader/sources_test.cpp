#include "../../analysis/sources.h"
#include <QElapsedTimer>
#include <QStringList>
#include <cstdio>
#include <initializer_list>

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return 1; } } while (false)

// おすすめの判定を、画面を開かずに架空の文だけで確かめます。
namespace
{
	const QStringList story{ u8"「今夜は、星がよく見えるね。」", u8"千春は窓を開けて、夜空を見上げた。",
		u8"「明日も、ここで会おう。」", u8"古い駅に、雨が降っていた。" };

	template <typename F> Moji::Sample source(qint64 id, F change, quint32 process = 1)
	{
		Moji::Sample sample{ id, process, {} };
		for (const auto& line : story) sample.add(change(line));
		return sample;
	}
	QString each(const QString& line, int times)
	{
		QString out;
		for (const auto c : line) out += QString(times, c);
		return out;
	}
	qint64 chosen(const QVector<Moji::Sample>& samples)
	{
		const auto results = Moji::assess(samples);
		for (int i = 0; i < samples.size(); ++i) if (results.at(i).recommended) return samples.at(i).id;
		return -1;
	}
}

int main()
{
	const auto clean = source(7, [](const QString& s) { return s; });
	const auto twice = source(1, [](const QString& s) { return each(s, 2); });
	const auto thrice = source(2, [](const QString& s) { return each(s, 3); });
	const auto phrase = source(3, [](const QString& s) { return s + s; });
	const auto lines = source(4, [](const QString& s) { return s + "\n" + s + "\n" + s; });
	const auto growing = source(5, [](const QString& s) { QString out; for (int i = 1; i <= s.size(); ++i) out += s.left(i); return out.left(160); });
	const auto markup = source(6, [](const QString& s) { return "%p-1;%f;[r]" + s + "\\n"; });
	// 正しく届く候補が後ろにあっても選びます。
	const QVector<Moji::Sample> all{ twice, thrice, phrase, lines, growing, markup, clean };
	CHECK(chosen(all) == 7);
	const auto results = Moji::assess(all);
	for (int i = 0; i < 5; ++i) CHECK(results.at(i).repeated && !results.at(i).hide);
	CHECK(!results.at(5).repeated && !results.at(6).repeated);
	CHECK(results.at(5).score < results.at(6).score);
	for (const auto& other : { twice, thrice, phrase, lines, growing, markup })
	{
		CHECK(chosen({ other, clean }) == 7);
		CHECK(chosen({ clean, other }) == 7);
		// ほかに本文がなければ、重複していても読める候補として示します。
		CHECK(chosen({ other }) == other.id);
	}
	// 同じ文を2回ずつ送る候補と、1文字ずつ伸びる文を別々に送る候補
	Moji::Sample resent{ 8, 1, {} }, typing{ 9, 1, {} };
	for (const auto& line : story) { resent.add(line); resent.add(line); }
	for (int i = 6; i <= story.at(1).size(); ++i) typing.add(story.at(1).left(i));
	CHECK(chosen({ resent, clean }) == 7 && chosen({ typing, clean }) == 7);
	// 文字化けが混ざる候補より、混ざらない候補を選びます。
	const auto damaged = source(10, [](const QString& s) { return s + QChar(0xfffd) + u8"とても長い文章が続いていきます。"; });
	CHECK(chosen({ damaged, clean }) == 7);
	CHECK(Moji::measure(u8"縺薙ｓ縺ｫ縺｡縺ｯ").kind == Moji::Kind::Broken);
	// 読めない文字の代わりに「？」が1文字ごとに挟まる候補は、一部の文が読めてもおすすめにしません。
	const auto scatter = [](const QString& s) { QString out = u8"？？？「"; for (const auto c : s) { out += u8"？"; out += c; } return out + u8"？」"; };
	const auto marked = source(13, scatter);
	CHECK(chosen({ marked, clean }) == 7 && chosen({ marked }) == -1);
	Moji::Sample mixed{ 14, 1, {} };
	for (int i = 0; i < 6; ++i) mixed.add(i % 3 ? story.at(i % 4) : scatter(story.at(i % 4)) + story.at(1) + story.at(3));
	CHECK(mixed.latest().kind == Moji::Kind::Body && chosen({ mixed }) == -1);
	CHECK(Moji::assess({ mixed }).first().kind == Moji::Kind::Broken);
	CHECK(Moji::measure(u8"？「窓？「を？「開？「けた？「」").kind == Moji::Kind::Broken);
	for (const auto* text : { u8"？？？「だれか、そこにいるの？」", u8"「え？え？え？　どういうこと？」", u8"「何？誰？どこ？　ねえ、教えてよ」",
		u8"「本当？　うそ？　ねえ、本当なの？？」" })
		CHECK(Moji::measure(text).kind == Moji::Kind::Body);
	// ふつうの文章にある繰り返しは、重複と見なしません。
	for (const auto* text : { u8"「ああああっ……！　いやあああっ！！」", u8"「もしもし、もしもし？　聞こえてる？」", u8"ドキドキしながら、そっと扉を開けた。",
		u8"「待って、待ってよ！　置いていかないで！」", u8"母はとても優しくて、母の母もとても優しかったと聞いている。",
		u8"「分かってる。分かってるけど、どうしても気になるんだ」" })
		CHECK(Moji::measure(text).repetition < 25);
	// 短い返事が続いても、本文の候補から外しません。
	Moji::Sample replies{ 11, 1, {} };
	for (const auto* text : { u8"「うん」", u8"「うん」", u8"「はい、どうぞ。」", u8"「ありがとう。大切にするね。」" }) replies.add(text);
	CHECK(!Moji::assess({ replies }).first().repeated);
	// 片方が止まったまま、もう片方に6文続けて届いたときだけ、追い越したと見なします。
	Moji::Sample quiet{ 15, 1, {} }, active{ 16, 1, {} };
	quiet.add(story.at(0), 3);
	for (int i = 0; i < 6; ++i) active.add(story.at(i % 4), 3 + i);
	CHECK(!Moji::overtaken(quiet, active));
	active.add(story.at(2), 9);
	CHECK(Moji::overtaken(quiet, active) && !Moji::overtaken(active, quiet));
	// ゲームごとに別々に選びます。
	const auto results2 = Moji::assess({ clean, source(12, [](const QString& s) { return s + s; }, 2) });
	CHECK(results2.at(0).recommended && results2.at(1).recommended);
	// 同じ文字が続く長い文でも、判定に時間をかけません。以前はこの1,000件に10秒近くかかっていました。
	QElapsedTimer timer;
	timer.start();
	for (int i = 0; i < 1000; ++i) Moji::measure(QString(u8"あい").repeated(80));
	std::printf("1000 worst lines: %lld ms\n", timer.elapsed());
	CHECK(timer.elapsed() < 2000);
	std::puts("OK");
	return 0;
}
