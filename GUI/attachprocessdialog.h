#pragma once

#include "processlist.h"
#include "qtcommon.h"
#include "ui_attachprocessdialog.h"
#include <QStandardItemModel>
#include <functional>

class Button;
class QLabel;
class QTimer;

// 起動中のゲームを選ぶ画面です。開いている間は、一覧を自動で最新の状態にします。
class AttachProcessDialog : public QDialog
{
public:
	explicit AttachProcessDialog(QWidget* parent, std::vector<ProcessInfo> processes,
		std::function<std::vector<ProcessInfo>()> read = nullptr);
	DWORD SelectedProcessId() const;
	bool needsOtherEdition() const;
	void reviewSelection(DWORD processId);
	void accept() override;

private:
	void updateList(const std::vector<ProcessInfo>& processes);
	void applyFilters();
	void updateAction();
	DWORD typedId() const;
	int rowOf(DWORD processId) const;
	void select(int row);

	Ui::AttachProcessDialog ui;
	QStandardItemModel model;
	QLabel* empty = nullptr;
	Button* action = nullptr; // 「決定」。選べるようになると光ります
	DWORD reviewed = 0; // もう一方の版から引き継いだ候補。絞り込みで隠しません。
	QString notice; // 引き継ぎの結果。選び直すまで表示します。
	int visible = 0;
};
