#pragma once
#include <QString>
#include <QVector>

namespace Moji
{
	enum class Kind { Waiting, Body, Name, Menu, Broken, Other };

	// 届いた1文と、その文だけを見て分かること
	struct Line
	{
		QString text;
		Kind kind = Kind::Waiting;
		int score = 0;
		quint64 turn = 0; // 届いた順番。別の抽出元との前後を比べます
		int repetition = 0; // 同じ文字や語句の繰り返しが占める割合(%)
	};
	Line measure(const QString& text);

	struct Sample
	{
		static constexpr int LIMIT = 6;
		qint64 id;
		quint32 process;
		QVector<Line> recent; // 古い順に、直近のLIMIT件まで

		void add(const QString& text, quint64 turn = 0);
		Line latest() const { return recent.isEmpty() ? Line() : recent.last(); }
	};

	struct Assessment
	{
		Kind kind = Kind::Waiting;
		int score = 0;
		bool repeated = false; // 文字列が重複して届いている
		bool garbled = false; // 文字化けした文が目立つ。本文らしい文が混ざっていても推薦しない
		bool duplicate = false; // 別の抽出元と同じ内容
		bool hide = false;
		bool recommended = false;
	};

	// 片方の文が止まっている間に、もう片方へLIMIT件続けて届いたか
	bool overtaken(const Sample& quiet, const Sample& active);

	// 入力順を保ち、ゲームごとに独立して判定します。
	QVector<Assessment> assess(const QVector<Sample>& samples);
}
