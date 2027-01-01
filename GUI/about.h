#pragma once
#include <QDialog>

class QSettings;

// 版の番号、更新の確認、開発元とライセンスをまとめた画面
class AboutDialog final : public QDialog
{
public:
	AboutDialog(QWidget* parent, QSettings& settings, const QString& credits);
};
