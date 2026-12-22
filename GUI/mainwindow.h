#pragma once

#include "qtcommon.h"

class MainWindow : public QMainWindow
{
public:
	explicit MainWindow(QWidget *parent = nullptr);
	~MainWindow();
private:
	void closeEvent(QCloseEvent*);
	bool nativeEvent(const QByteArray& type, void* message, long* result) override;
};
