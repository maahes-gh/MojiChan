#pragma once

#include "ui_mainwindow.h"
#include <QMutex>
#include <QHash>
#include <functional>
#include "../analysis/sources.h"
#include "gamelog.h"

class QDialog;
class QFormLayout;
class QSettings;
class QTimer;

// 画面と履歴の保存はゲームに接続せずにテストできます。
class Reader : public Ui::MainWindow
{
public:
	void setup(QMainWindow* window, QSettings& settings);
	void syncSettings();
	void setReadingFont(QFont font);
	bool darkMode() const;
	void setDarkMode(bool dark);
	// 設定画面に配色と文字サイズの欄を加えます。変更はすぐ画面に映し、保存せずに閉じたら元に戻します。
	void addDisplaySettings(QDialog* dialog, QFormLayout* layout);
	void setGameSource(bool game);
	void showHistory(const QString& text, quint64 sequence);
	bool appendSentence(qint64 id, const QString& text, quint64 sequence);
	int sourceForGame() const;
	void addSource(qint64 id, quint32 process, const QString& label, const QString& key, const QString& details, const QString& identity = {});
	void removeSource(int index);
	void openGame(quint32 process, const QString& path, const QString& previous = {});
	void showGame(quint32 process, const QString& name, const QString& details = {});
	void closeGame(quint32 process);
	bool knowsGame(const QString& path) const;
	void forgetGame(const QString& path);
	void remember(int index);
	int restoredSource() const;
	void flushLog();
	QString logFolder() const;
	QString logFile(quint32 process) const { return games.value(process).log; }
	bool keepsLog() const;
	void setKeepsLog(bool keep);
	static bool sameGame(const QString& a, const QString& b);
	void queuePreview(qint64 id, QString text);
	// 届いた文を判定して一覧を更新し、必要ならおすすめへ切り替えます。
	void refreshSources(bool force = false);
	// 一覧とおすすめだけを更新します。表示する抽出元は変えません。
	void updateSources();
	int recommendation() const { return suggested; }
	// おすすめが見つかったときに、画面をその抽出元に切り替える処理
	std::function<void(int)> showSource;
	static QString saveUtf8(const QString& path, const QString& text);

private:
	// 表示中の文章のうち、まだ記録していない部分をゲーム別のファイルに書き足します。
	void recordShown();
	void applyTheme(bool dark);
	void updateActions();
	void setSourceVisible(int index, bool visible);
	int steadySuggestion();
	bool betterSource(int current, int other) const;
	int automaticSource() const;
	QSettings* preferences = nullptr;
	bool canExport = false;
	quint64 displayedSequence = 0;
	int suggested = -1;
	quint64 turn = 0; // 届いた文をまとめて判定した回数
	QTimer* previewTimer = nullptr;
	QTimer* tidyTimer = nullptr; // 抽出元が消えた後の判定をまとめます
	QMutex previewLock;
	QHash<qint64, QStringList> pending;
	QVector<Moji::Sample> samples;
	QVector<Moji::Assessment> ranking; // samplesと同じ順の判定結果
	QVector<QString> identities; // samplesと同じ順の、次の起動でも変わらない名前
	struct Game
	{
		QString key, choice, log; // 設定の名前、前回選んだ抽出元、自動保存先
		qint64 manualId = -1, autoId = -1; // 利用者が選んだ抽出元と、自動で切り替えた抽出元
		bool dated = false; // 今回の日時を自動保存に書いたか
		qint64 suggestedId = -1; // 今のおすすめ
		qint64 leaderId = -1; // おすすめより大きく点が高い候補
		int lead = 0; // leaderIdが高い点を保って文を受け取った回数
		quint64 leadTurn = 0; // leadを最後に調べた時点
	};
	QHash<quint32, Game> games;
	GameLog gameLog;
	QString unrecorded; // 表示中の文章のうち、まだ記録していない部分
	QHash<qint64, quint64> recorded; // 抽出元ごとの記録済みの位置
	QTimer* logTimer = nullptr;
	QString logError;
};
