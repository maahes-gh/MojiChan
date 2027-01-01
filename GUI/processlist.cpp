#include "common.h"
#include "processlist.h"
#include "module.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QPixmap>
#include <shellapi.h>
#include <algorithm>

// Qtの本体に入っている変換です。アイコン1つのために別のDLLを同梱せずに済みます。
Q_GUI_EXPORT QPixmap qt_pixmapFromWinHICON(HICON icon);

namespace
{
	QString text(const std::wstring& value) { return QString::fromStdWString(value); }

	struct Window { DWORD process; QString title; };

	// 表示中のウィンドウを、手前にあるものから順に集めます。
	std::vector<Window> visibleWindows()
	{
		std::vector<Window> windows;
		EnumWindows([](HWND handle, LPARAM result) -> BOOL
		{
			wchar_t title[512] = {};
			if (!IsWindowVisible(handle) || !GetWindowTextW(handle, title, 512)) return TRUE;
			DWORD process = 0;
			GetWindowThreadProcessId(handle, &process);
			reinterpret_cast<std::vector<Window>*>(result)->push_back({ process, QString::fromWCharArray(title).simplified() });
			return TRUE;
		}, reinterpret_cast<LPARAM>(&windows));
		return windows;
	}
}

bool ProcessList::isGameRenderer(const QString& path)
{
	const QFileInfo file(path);
	if (QFileInfo::exists(file.absoluteDir().filePath("nw.dll"))) return true; // NW.jsで作られたゲーム
	const auto place = QDir::fromNativeSeparators(path);
	if (place.contains("/steamapps/", Qt::CaseInsensitive)) return true;
	for (const auto* apps : { ":/Program Files", "/WindowsApps/", "/AppData/" })
		if (place.contains(apps, Qt::CaseInsensitive)) return false;
	return true;
}

QIcon ProcessList::iconFor(const QString& path)
{
	static QHash<QString, QIcon> icons;
	auto& icon = icons[path];
	if (!icon.isNull()) return icon;
	HICON handle = nullptr;
	ExtractIconExW(path.toStdWString().c_str(), 0, &handle, nullptr, 1);
	QPixmap image(32, 32);
	if (handle)
	{
		image = qt_pixmapFromWinHICON(handle);
		DestroyIcon(handle);
	}
	else image.fill(Qt::transparent);
	return icon = QIcon(image);
}

std::vector<ProcessInfo> ProcessList::read()
{
	QHash<DWORD, int> order;
	const auto windows = visibleWindows();
	for (int i = 0; i < int(windows.size()); ++i)
		if (!windows[i].title.isEmpty() && !order.contains(windows[i].process)) order.insert(windows[i].process, i);

	const auto self = QFileInfo(QCoreApplication::applicationFilePath()).fileName();
	QHash<DWORD, ProcessInfo> found;
	std::vector<ProcessInfo> result;
	for (const auto& [id, path] : GetAllProcesses())
	{
		if (!path || (!showSystem && path->find(L":\\Windows\\") != std::wstring::npos)) continue;
		auto info = cache.value(id);
		if (info.path != text(*path))
		{
			info = {};
			info.processId = id;
			info.path = text(*path);
			info.processName = QFileInfo(info.path).fileName();
			info.is64Bit = IsProcess64Bit(id);
			info.isRenderer = IsRendererProcess(id) && isGameRenderer(info.path);
			info.known = knows && knows(info.path);
		}
		if (info.processName.compare(self, Qt::CaseInsensitive) == 0) continue;
		const auto window = order.constFind(id);
		info.windowTitle = window == order.cend() ? QString() : windows[*window].title;
		found.insert(id, info);
		result.push_back(info);
	}
	cache.swap(found);
	std::stable_sort(result.begin(), result.end(), [&](const auto& one, const auto& two)
	{
		if (one.known != two.known) return one.known;
		const int last = int(windows.size());
		const int first = order.value(one.processId, last), second = order.value(two.processId, last);
		if (first != second) return first < second;
		return QString::compare(one.processName, two.processName, Qt::CaseInsensitive) < 0;
	});
	return result;
}
