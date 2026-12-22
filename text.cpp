#ifdef _WIN64
#define ARCH "x64"
#else
#define ARCH "x86"
#endif

// 画面、接続処理、抽出エンジンで共有する日本語の文言です。
const char* ATTACH = u8"ゲームを選択";
const char* LAUNCH = u8"ゲームを起動";
const char* CONFIG = u8"ゲーム設定";
const char* FORGET = u8"接続を切って保存設定を削除";
const char* RESTART_AS_ADMIN = u8"管理者として再起動";
const char* ADD_HOOK = u8"フックを追加";
const char* REMOVE_HOOKS = u8"フックを削除";
const char* SAVE_HOOKS = u8"フックを保存";
const char* SEARCH_FOR_HOOKS = u8"フックを検索";
const char* SETTINGS = u8"設定";
const char* OPEN_LOG = u8"このゲームの履歴を開く";
const char* SAVE_LOG = u8"読んだ文章をゲームごとに自動で保存する";
const char* CLEAR_CURRENT_THREAD = u8"この抽出元の履歴を消去";
const char* SELECT_PROCESS = u8"ゲームを選択";
const char* ATTACH_INFO = u8"読みたいゲームを選んでください。あとから起動したゲームも、自動で一覧に加わります。";
const char* HIDE_NO_TITLE_PROCESS = u8"ウィンドウのないものを隠す";
const char* SELECT_PROCESS_INFO = u8"起動するゲームを選んでください。直接入力するときは、実行ファイルの場所を「C:」などから書きます。";
const char* FROM_COMPUTER = u8"PC内のファイルから選ぶ";
const char* PROCESSES = u8"実行ファイル (*.exe)";
const char* CODE_INFODUMP = u8R"(読み取りコードを入力
R{S|Q|V|M}[null_length<][codepage#]@addr
または
フックコードを入力
H{A|B|W|H|S|Q|V|M}[F][null_length<][N][codepage#][padding+]data_offset[*deref_offset][:split_offset[*deref_offset]]@addr[:module[:func]]
codepage/null_length以外の数値はすべて16進数です。
デフォルトのコードページは932 (Shift-JIS) です（設定で変更可能）。
A/B: コードページ文字 リトル/ビッグエンディアン
W: UTF-16 文字
H: 2バイトの16進数
S/Q/V/M: コードページ/UTF-16/UTF-8/16進数文字列
F: 文字列をテキストの全行として処理
N: コンテキストを使用しない
null_length: 文字列に使用されるヌル終端の長さ
padding: 文字列前のパディング長 (例: C構造体 { int64_t size; char string[500]; } は padding = 8)
負の値はレジスタを指します:
-4:EAX, -8:ECX, -C:EDX, -10:EBX, -14:ESP, -18:EBP, -1C:ESI, -20:EDI
-C:RAX, -14:RBX, -1C:RCX, -24:RDX など
* はポインタのデリファレンスを意味します)";
const char* SAVE_SETTINGS = u8"設定を保存";
const char* USE_JP_LOCALE = u8"日本語の地域設定で起動しますか？";
const char* FAILED_TO_CREATE_CONFIG_FILE = u8"設定ファイル \"%1\" の作成に失敗しました";
const char* HOOK_SEARCH_UNSTABLE_WARNING = u8"検索中にゲームが終了することがあります。先にゲームをセーブしてください。";
const char* HOOK_SEARCH_STARTING_VIEW_CONSOLE = u8"フック検索を準備しています。動作ログを確認してください。";
const char* SEARCH_CJK = u8"中国語・日本語・韓国語の文字を検索";
const char* SEARCH_PATTERN = u8"検索パターン (16進数のバイト列)";
const char* SEARCH_DURATION = u8"検索時間 (ms)";
const char* SEARCH_MODULE = u8"モジュール内を検索";
const char* PATTERN_OFFSET = u8"パターン開始位置からのオフセット";
const char* MAX_HOOK_SEARCH_RECORDS = u8"検索結果の上限";
const char* MIN_ADDRESS = u8"最小アドレス (16進数)";
const char* MAX_ADDRESS = u8"最大アドレス (16進数)";
const char* STRING_OFFSET = u8"文字列オフセット (16進数)";
const char* HOOK_SEARCH_FILTER = u8"正規表現に一致する結果のみ表示";
const char* TEXT = u8"テキスト";
const char* CODEPAGE = u8"コードページ";
const char* SEARCH_FOR_TEXT = u8"特定のテキストを検索";
const char* START_HOOK_SEARCH = u8"フック検索を開始";
const char* SAVE_SEARCH_RESULTS = u8"検索結果を保存";
const char* TEXT_FILES = u8"テキストファイル (*.txt)";
const char* DOUBLE_CLICK_TO_REMOVE_HOOK = u8"ダブルクリックでフックを削除";
const char* FILTER_REPETITION = u8"同じ文字列の繰り返しを取り除く";
const char* AUTO_ATTACH = u8"履歴のゲームに自動接続する";
const char* JP_LOCALE_PROMPT = u8"毎回確認する";
const char* JP_LOCALE_ALWAYS = u8"常に使用する";
const char* JP_LOCALE_NEVER = u8"使用しない";
const char* ATTACH_SAVED_ONLY = u8"フックを保存したゲームに自動接続する";
const char* SHOW_SYSTEM_PROCESSES = u8"ゲームの選択画面にWindowsのプログラムも表示する";
const char* DEFAULT_CODEPAGE = u8"文字コードの番号 (932はShift-JIS)";
const char* FLUSH_DELAY = u8"一文の確定までの待ち時間 (ミリ秒)";
const char* FLUSH_DELAY_SPACING = u8"続けて受け取った文字列の区切り";
const char* FLUSH_DELAY_SPACING_OFF = u8"なし";
const char* FLUSH_DELAY_SPACING_SPACE = u8"空白";
const char* FLUSH_DELAY_SPACING_NEWLINE = u8"改行";
const char* MAX_BUFFER_SIZE = u8"一度に受け取る文の最大の長さ";
const char* MAX_HISTORY_SIZE = u8"抽出元ごとに残す履歴の最大の長さ";
const char* LIMIT_STRING_LENGTH = u8"この長さ以上の文を除外する (0で無効)";
const char* CONFIG_JP_LOCALE = u8"日本語の地域設定でゲームを起動";
const wchar_t* CL_OPTIONS = L"ゲームを指定するには、-p の後にプロセスIDまたは実行ファイル名を入力してください。";
const wchar_t* CONSOLE = L"コンソール";
const wchar_t* ABOUT = ARCH LR"(版です。Artikashさんが開発したTextractorと、Chenx221さんたちの改良版をもとにしています。
https://github.com/Artikash/Textractor
https://github.com/Chenx221/Textractor

ライセンスはGPLv3です。全文はLICENSE、貢献者の一覧はdocs/CREDITS.mdをご覧ください。
画面にはQt 5.13.2 (Copyright (C) The Qt Company Ltd. and other contributors)をLGPLv3で使用しています。
同梱しているソフトウェアのライセンスはlicensesフォルダーにあります。)";
const wchar_t* ALREADY_INJECTED = L"MojiChan　すでに接続しています";
const wchar_t* NEED_32_BIT = L"MojiChan　このゲームには32ビット版を使ってください。";
const wchar_t* NEED_64_BIT = L"MojiChan　このゲームには64ビット版を使ってください。";
const wchar_t* INJECT_FAILED = L"MojiChan　ゲームに接続できませんでした";
const wchar_t* TEXTHOOK_MISSING = L"MojiChan　抽出用のtexthook.dllが見つかりません。アプリのファイルが揃っているか確認してください。";
const wchar_t* LAUNCH_FAILED = L"MojiChan　起動に失敗しました";
const wchar_t* INVALID_CODE = L"MojiChan　無効なコード";
const wchar_t* INVALID_CODEPAGE = L"MojiChan　文字を変換できませんでした。設定でコードページを確認してください。";
const char* PIPE_CONNECTED = u8"MojiChan　パイプが接続されました";
const char* INSERTING_HOOK = u8"MojiChan　フックを挿入中: %s";
const char* REMOVING_HOOK = u8"MojiChan　フックを削除中: %s";
const char* HOOK_FAILED = u8"MojiChan　フックの挿入に失敗しました";
const char* TOO_MANY_HOOKS = u8"MojiChan　フック数が上限に達しました";
const char* HOOK_SEARCH_STARTING = u8"MojiChan　フック検索を開始します";
const char* HOOK_SEARCH_INITIALIZING = u8"MojiChan　フック検索を初期化中 (%f%%)";
const char* NOT_ENOUGH_TEXT = u8"MojiChan　検索に必要なテキストが不足しています";
const char* HOOK_SEARCH_INITIALIZED = u8"MojiChan　%zd 個のフックで検索を初期化しました";
const char* MAKE_GAME_PROCESS_TEXT = u8"MojiChan　次の %d 秒間にゲーム内でテキストを進めてください";
const char* HOOK_SEARCH_FINISHED = u8"MojiChan　フック検索終了。%d 件の結果が見つかりました";
const char* OUT_OF_RECORDS_RETRY = u8"MojiChan　検索レコード不足です。必要に応じて再試行してください";
const char* FUNC_MISSING = u8"MojiChan　関数が見つかりません";
const char* MODULE_MISSING = u8"MojiChan　モジュールが見つかりません";
const char* GARBAGE_MEMORY = u8"MojiChan　メモリが常に変化しているため読み取れません";
const char* SEND_ERROR = u8"MojiChan　送信エラー (Hコードが正しくない可能性があります)";
const char* READ_ERROR = u8"MojiChan　読み取りエラー (Rコードが正しくない可能性があります)";
const char* HIJACK_ERROR = u8"MojiChan　ハイジャックエラー";
const char* COULD_NOT_FIND = u8"MojiChan　テキストが見つかりませんでした";
const char* FONT = u8"フォント";
