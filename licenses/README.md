# 同梱しているソフトウェアのライセンス

MojiChan本体は[GPLv3](../LICENSE)で配布しています。ソースコードは[GitHubのリポジトリ](https://github.com/maahes-gh/MojiChan)にあり、配布ファイルと同じ版は、リリースと同じ名前のタグから取得できます。もとになったソフトウェアと開発者は[貢献者の一覧](../docs/CREDITS.md)にまとめています。

次のソフトウェアも含んでいます。

| 名前 | 含まれる場所 | ライセンス | 入手元 |
| --- | --- | --- | --- |
| Qt 5.13.2 | `Qt5*.dll`、`platforms`、`translations` | [LGPLv3](LGPL-3.0.txt) | [ソースコード](https://download.qt.io/new_archive/qt/5.13/5.13.2/single/) |
| Locale Emulator Core | `LoaderDll.dll`、`LocaleEmulator.dll` | [LGPLv3](LGPL-3.0.txt) | [ソースコード](https://github.com/xupefei/Locale-Emulator-Core) |
| MinHook | `texthook.dll` | [2条項BSDなど](MinHook.txt) | [使用した版](https://github.com/Chenx221/minhook/tree/e0af7ed81dee4cc57ca3b674ed66527979f288be) |
| Boost.Regex 1.91.0 | `texthook.dll` | [Boost Software License 1.0](BSL-1.0.txt) | [ソースコード](https://github.com/boostorg/regex/tree/boost-1.91.0) |
| JSON for Modern C++ 3.12.0 | `texthook.dll` | [MIT License](nlohmann-json.txt) | [ソースコード](https://github.com/nlohmann/json/tree/v3.12.0) |
| Microsoft Visual C++ランタイム | `msvcp140.dll`、`vcruntime140*.dll` | Visual Studioのライセンス条項(再頒布可能なコード) | [Microsoftの説明](https://learn.microsoft.com/cpp/windows/redistributing-visual-cpp-files) |

Qtは、The Qt Company Ltd.とその他の貢献者が著作権を持つソフトウェアです。MojiChanでは改変せずに使っています。`Qt5*.dll`を、同じ版と互換性のあるものに差し替えることもできます。Qtに含まれるほかのソフトウェアは、[Qt 5.13のライセンス一覧](https://doc.qt.io/archives/qt-5.13/licenses-used-in-qt.html)で確認できます。

Locale Emulator Coreの2つのDLLは、Textractorから引き継いだものです。32ビットのゲームを日本語の地域設定で起動するときに使います。
