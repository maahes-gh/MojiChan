#include "sources.h"
#include <QHash>
#include <QSet>
#include <vector>

namespace
{
	using namespace Moji;

	// 本文の割合がこの値を超えて繰り返しなら、重複して届いていると見なします。
	constexpr int REPEATED = 25;

	bool isHalfKana(ushort u) { return u >= 0xff61 && u <= 0xff9f; }

	// 「？今？夜？は？」のように、読めない文字の代わりの記号が1文字ごとに挟まっているか
	bool hasScatteredMarks(const QString& text)
	{
		static const QString marks = u8"?？□■〓\ufffd";
		QSet<QChar> between;
		int covered = 0;
		for (int i = 0; i < text.size(); ++i)
		{
			const auto mark = text.at(i);
			if (!marks.contains(mark)) continue;
			// 次の同じ記号までに文字が1つだけあるものを数えます。文字に付いた括弧や句読点は1つまで許します。
			QChar letter;
			int length = 0;
			for (int next = i + 1; next < text.size() && next <= i + 3; ++next)
			{
				const auto c = text.at(next);
				if (c == mark)
				{
					length = next - i;
					break;
				}
				if (!c.isLetterOrNumber()) continue;
				if (!letter.isNull()) break;
				letter = c;
			}
			if (length < 2 || letter.isNull()) continue;
			between.insert(letter);
			covered += length;
		}
		// 「え？え？え？」や「何？誰？」は、ふつうの文章にもあります。
		return between.size() >= 3 && covered * 10 >= text.size();
	}

	Kind classify(const QString& text)
	{
		if (text.isEmpty()) return Kind::Waiting;
		static const QSet<QString> menus{ u8"セーブ", u8"ロード", u8"設定", u8"タイトルに戻る",
			u8"スキップ", u8"終了", u8"はじめから", u8"つづきから", u8"オプション", u8"戻る" };
		if (menus.contains(text)) return Kind::Menu;

		int japanese = 0, kana = 0, damage = 0, punctuation = 0, uncommon = 0, halfKana = 0;
		for (const auto c : text)
		{
			const auto u = c.unicode();
			if (u == 0xfffd || c.category() == QChar::Other_Control) ++damage;
			if (QStringLiteral("縺繧譁蜿莠蝗").contains(c)) ++uncommon;
			if (QStringLiteral("「」『』。、！？…").contains(c)) ++punctuation;
			if (isHalfKana(u)) ++halfKana;
			if (u >= 0x3041 && u <= 0x30ff) ++kana;
			else if (u >= 0x3400 && u <= 0x9fff) ++japanese;
		}
		if (damage >= 2 || uncommon >= 3 || (uncommon && halfKana >= 2) || hasScatteredMarks(text)) return Kind::Broken;
		if (kana && (punctuation || kana + japanese >= 7)) return Kind::Body;
		if (!punctuation && text.size() <= 5 && japanese + kana == text.size()) return Kind::Name;
		return Kind::Other;
	}

	// 読む文章には出にくい文字の分だけ点を引きます。文字化けの跡は、内部の命令の記号より重く数えます。
	int oddCharacters(const QString& text)
	{
		int penalty = 0;
		for (const auto c : text)
		{
			const auto u = c.unicode();
			if (u == 0xfffd || c.category() == QChar::Other_Control || c.category() == QChar::Other_PrivateUse
				|| c.category() == QChar::Other_NotAssigned) penalty += 20;
			else if ((u >= 0xc0 && u <= 0xff && u != 0xd7 && u != 0xf7) || (u >= 0xac00 && u <= 0xd7a3)
				|| QStringLiteral("%\\{}[]<>;=_#@|").contains(c)) penalty += 5;
		}
		return qMin(penalty, 40);
	}

	// 「「今今夜夜」のように、1文字ずつ重なっている割合
	int doubledCharacters(const QString& text)
	{
		// 「ああっ……」のように、ふつうの文章でも続く文字は数えません。
		static const QString natural = u8"ーー…‥・―─〜～！？!?.。、っッぁぃぅぇぉァィゥェォあいうえおアイウエオんンwｗ";
		int counted = 0, doubled = 0;
		for (int i = 0; i < text.size(); ++i)
		{
			if (natural.contains(text.at(i))) continue;
			++counted;
			if (i && text.at(i) == text.at(i - 1)) ++doubled;
		}
		return counted >= 4 ? doubled * 100 / counted : 0;
	}

	// 「今夜は今夜は」や、1文字ずつ伸びる文を並べたもののように、前に出た語句が占める割合
	int repeatedPhrases(const QString& text)
	{
		const int size = text.size();
		if (!size) return 0;
		// 位置iから始まる語句が、3種類の文字を含むまでの長さ。届かなければsizeより長くします。
		std::vector<int> varied(size);
		// matches[j]は、位置iとjから同じ文字が続く長さ。iを後ろから1つずつ進め、前の段を使って求めます。
		std::vector<int> matches(size + 1), longest(size);
		for (int i = size - 1; i >= 0; --i)
		{
			QChar first = text.at(i), second;
			int length = 1;
			while (i + length < size && (text.at(i + length) == first || second.isNull() || text.at(i + length) == second))
			{
				if (text.at(i + length) != first) second = text.at(i + length);
				++length;
			}
			varied[i] = i + length < size ? length + 1 : size + 1;
			for (int j = 0; j < i; ++j)
			{
				const int same = matches[j] = text.at(j) == text.at(i) ? matches[j + 1] + 1 : 0;
				// 離れた場所の「している」などは自然なので、直後の繰り返しだけ短い語句も数えます。
				if (same >= (j + same >= i ? 3 : 5) && same >= varied[i]) longest[i] = qMax(longest[i], same);
			}
		}
		int covered = 0;
		for (int i = 3; i < size; i += qMax(longest[i], 1)) covered += longest[i];
		return covered * 100 / size;
	}
}

Moji::Line Moji::measure(const QString& raw)
{
	Line line;
	line.text = raw.simplified();
	line.kind = classify(line.text);
	auto letters = line.text;
	letters.remove(' ');
	line.repetition = qMax(doubledCharacters(letters), repeatedPhrases(letters));
	switch (line.kind)
	{
	// 重複で長くなった文が有利にならないよう、繰り返しを除いた長さで比べます。
	case Kind::Body: line.score = 65 + qMin(letters.size() * (100 - line.repetition) / 100, 20) - oddCharacters(letters); break;
	case Kind::Name: line.score = 25; break;
	case Kind::Other: line.score = 15; break;
	case Kind::Menu: line.score = 5; break;
	default: break;
	}
	return line;
}

void Moji::Sample::add(const QString& text, quint64 turn)
{
	auto line = measure(text);
	line.turn = turn;
	if (!recent.isEmpty() && recent.last().text.size() >= 6)
	{
		// 同じ文の送り直しと、前の文を丸ごと含む文(1文字ずつ伸びる表示など)も繰り返しです。
		const auto& before = recent.last().text;
		if (line.text.contains(before)) line.repetition = qMax(line.repetition, before.size() * 100 / line.text.size());
	}
	recent.append(line);
	if (recent.size() > LIMIT) recent.removeFirst();
}

bool Moji::overtaken(const Sample& quiet, const Sample& active)
{
	return active.recent.size() == Sample::LIMIT && active.recent.first().turn > quiet.latest().turn;
}

QVector<Moji::Assessment> Moji::assess(const QVector<Sample>& samples)
{
	QVector<Assessment> results(samples.size());
	QVector<bool> damaged(samples.size());
	QHash<quint32, int> best;
	QHash<quint32, QSet<QPair<QString, QString>>> seen;
	const auto better = [&](int a, int b) {
		// 重複のない候補、文字化けが一度もない候補の順に必ず優先し、同じ条件なら点数で比べます。
		if (results.at(a).repeated != results.at(b).repeated) return !results.at(a).repeated;
		if (damaged.at(a) != damaged.at(b)) return !damaged.at(a);
		return results.at(a).score > results.at(b).score;
	};
	for (int i = 0; i < samples.size(); ++i)
	{
		const auto& sample = samples.at(i);
		if (!sample.process || sample.recent.isEmpty()) continue;
		auto& result = results[i];
		const auto& latest = sample.recent.last();
		const auto previous = sample.recent.size() > 1 ? sample.recent.at(sample.recent.size() - 2) : Line();
		result.kind = latest.kind;
		int repetition = 0, bodies = 0, bodyScore = 0, broken = 0;
		for (const auto& line : sample.recent)
		{
			repetition += line.repetition;
			if (line.kind == Kind::Broken) ++broken;
			if (line.kind != Kind::Body) continue;
			++bodies;
			bodyScore += line.score;
		}
		// 本文の合間に名前や短い返事が届いても、種類を変えません。
		if (bodies * 2 >= sample.recent.size()) result.kind = Kind::Body;
		// 1文だけの偶然に左右されないよう、直近の文の平均を使います。
		result.repeated = repetition / sample.recent.size() >= REPEATED;
		result.score = result.kind == Kind::Body ? bodyScore / bodies + (bodies > 1 ? 10 : 0) : latest.score;
		result.score = qMax(0, result.score - broken * 10);
		damaged[i] = broken > 0;
		// 3件に1件以上が文字化けしていれば、最新の文がたまたま読めても文字化けとして扱います。
		result.garbled = broken * 3 >= sample.recent.size();
		if (result.garbled && result.kind == Kind::Body) result.kind = Kind::Broken;
		// 短い返答が一度重なっただけでは重複にしません。
		if (previous.text.size() >= 6 && latest.text.size() >= 6 && previous.text != latest.text)
		{
			const auto pair = qMakePair(previous.text, latest.text);
			auto& history = seen[sample.process];
			result.duplicate = history.contains(pair);
			history.insert(pair);
		}
		result.hide = result.duplicate || (latest.kind == Kind::Broken && previous.kind == Kind::Broken);
		if (!result.hide && result.kind == Kind::Body && (!best.contains(sample.process) || better(i, best.value(sample.process))))
			best[sample.process] = i;
	}
	for (int index : best) results[index].recommended = true;
	return results;
}
