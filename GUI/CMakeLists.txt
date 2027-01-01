configure_file(version.h.in "${CMAKE_CURRENT_BINARY_DIR}/version.h" @ONLY)
add_executable(MojiChan WIN32
	main.cpp
	exception.cpp
	mainwindow.cpp
	reader.cpp
	readerstyle.cpp
	controls.cpp
	motion.cpp
	theme.cpp
	updates.cpp
	about.cpp
	gamelog.cpp
	gametarget.cpp
	reader.h
	../analysis/sources.cpp
	attachprocessdialog.cpp
	processlist.cpp
	MojiChan.rc
	MojiChan.ico
)
# アイコンの画像だけを差し替えたときも、アプリをビルドし直します。
set_source_files_properties(MojiChan.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/MojiChan.ico")
target_precompile_headers(MojiChan REUSE_FROM pch)
target_include_directories(MojiChan PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(MojiChan host Qt5::Widgets shell32 winhttp dwmapi)

# 日本語の標準ダイアログ用データだけを配置します。
set(qt_ja "${qt5_install_prefix}/translations/qtbase_ja.qm")
if(NOT EXISTS "${qt_ja}")
	message(FATAL_ERROR "Qtの日本語ファイルが見つかりません。\n${qt_ja}")
endif()
# 画面とQtが使うVC++ランタイムも同じ場所に置きます。利用者が別に用意しなくても起動できます。
set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
include(InstallRequiredSystemLibraries)
set(runtime ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS})
list(FILTER runtime INCLUDE REGEX "/(msvcp140|vcruntime140|vcruntime140_1)[.]dll$")
if(NOT runtime)
	message(FATAL_ERROR "VC++ランタイムの再頒布用ファイルが見つかりません。")
endif()
add_custom_command(TARGET MojiChan POST_BUILD
	# 描画にはQt WidgetsとFusionを使用します。
	COMMAND Qt5::windeployqt --no-translations --no-plugins --no-compiler-runtime
		--no-svg --no-angle --no-opengl-sw --no-system-d3d-compiler
		--dir "$<TARGET_FILE_DIR:MojiChan>" "$<TARGET_FILE:MojiChan>"
	COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:MojiChan>/platforms"
	COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:Qt5::QWindowsIntegrationPlugin>" "$<TARGET_FILE_DIR:MojiChan>/platforms/"
	COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:MojiChan>/translations"
	COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${qt_ja}" "$<TARGET_FILE_DIR:MojiChan>/translations/"
	COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${runtime} "$<TARGET_FILE_DIR:MojiChan>/"
	VERBATIM
)

# 日本語ロケールでの起動は32ビット版のみ対応します。
if(CMAKE_SIZEOF_VOID_P EQUAL 4)
	add_custom_command(TARGET MojiChan POST_BUILD
		COMMAND "${CMAKE_COMMAND}" -E copy_if_different
			"${CMAKE_SOURCE_DIR}/assets/LoaderDll.dll"
			"${CMAKE_SOURCE_DIR}/assets/LocaleEmulator.dll"
			"$<TARGET_FILE_DIR:MojiChan>/"
		VERBATIM
	)
endif()
