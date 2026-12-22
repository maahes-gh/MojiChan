#include "common.h"
#include "gametarget.h"
#include "module.h"
#include <shellapi.h>

namespace
{
	std::optional<DWORD> parseId(const std::wstring& text)
	{
		auto isDigit = [](wchar_t character) { return character >= L'0' && character <= L'9'; };
		auto isHexDigit = [&](wchar_t character) { return isDigit(character) || (character >= L'a' && character <= L'f') || (character >= L'A' && character <= L'F'); };
		size_t offset = 0;
		int base = 10;
		if (text.size() > 2 && text[0] == L'0' && (text[1] == L'x' || text[1] == L'X')) { offset = 2; base = 16; }
		if (offset >= text.size()) return std::nullopt;
		for (size_t i = offset; i < text.size(); ++i)
			if (base == 16 ? !isHexDigit(text[i]) : !isDigit(text[i])) return std::nullopt;
		unsigned long long value = wcstoull(text.c_str() + offset, nullptr, base);
		if (value == 0 || value > 0xFFFFFFFFull) return std::nullopt;
		return (DWORD)value;
	}
}

std::vector<std::wstring> GameTarget::fromCommandLine(const wchar_t* commandLine)
{
	std::vector<std::wstring> targets;
	int count = 0;
	std::unique_ptr<LPWSTR[], Functor<LocalFree>> arguments(CommandLineToArgvW(commandLine, &count));
	// 先頭は、このアプリ自身の場所です。
	for (int i = 1; arguments && i < count; ++i)
	{
		const std::wstring argument = arguments[i];
		if (argument.size() < 2 || (argument[0] != L'/' && argument[0] != L'-') || (argument[1] != L'p' && argument[1] != L'P')) continue;
		targets.push_back(argument.substr(2));
	}
	return targets;
}

std::vector<DWORD> GameTarget::find(const std::wstring& target)
{
	if (target.empty()) return {};
	if (const auto id = parseId(target)) return { *id };
	std::vector<DWORD> games;
	for (const auto& [id, path] : GetAllProcesses())
		if (path && matchesPath(*path, target)) games.push_back(id);
	return games;
}

bool GameTarget::matchesPath(const std::wstring& processPath, const std::wstring& target)
{
	std::filesystem::path path(processPath);
	std::wstring fileName = path.filename().wstring();
	if (_wcsicmp(fileName.c_str(), target.c_str()) == 0) return true;
	if (std::filesystem::path(target).extension().empty() && _wcsicmp(path.stem().wstring().c_str(), target.c_str()) == 0) return true;
	if (target.size() <= processPath.size())
	{
		size_t offset = processPath.size() - target.size();
		if ((offset == 0 || processPath[offset - 1] == L'\\') && _wcsicmp(processPath.c_str() + offset, target.c_str()) == 0) return true;
	}
	return false;
}
