cmake_minimum_required(VERSION 3.16)
project(ReaderTests LANGUAGES CXX)
include(../../cmake/MsvcIncludes.cmake)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/../../GUI")
find_package(Qt5 5.13 CONFIG REQUIRED COMPONENTS Widgets)
# 更新の確認では、今の版として1.0.0を使います。
set(PROJECT_VERSION 1.0.0)
set(PROJECT_VERSION_MAJOR 1)
set(PROJECT_VERSION_MINOR 0)
set(PROJECT_VERSION_PATCH 0)
configure_file(../../GUI/version.h.in "${CMAKE_CURRENT_BINARY_DIR}/version.h" @ONLY)
add_executable(ReaderTests main.cpp ../../GUI/reader.h ../../GUI/reader.cpp ../../GUI/readerstyle.cpp ../../GUI/gamelog.cpp
    ../../GUI/controls.cpp ../../GUI/motion.cpp ../../GUI/theme.cpp ../../GUI/updates.cpp ../../GUI/about.cpp
    ../../analysis/sources.cpp ../../GUI/attachprocessdialog.cpp ../../GUI/processlist.cpp ../../GUI/gametarget.cpp ../../text.cpp)
target_compile_features(ReaderTests PRIVATE cxx_std_17)
target_compile_options(ReaderTests PRIVATE /utf-8)
target_include_directories(ReaderTests PRIVATE ../../GUI ../../include "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(ReaderTests PRIVATE Qt5::Widgets winhttp dwmapi)
get_target_property(qmake Qt5::qmake IMPORTED_LOCATION)
get_filename_component(qt_bin "${qmake}" DIRECTORY)
add_custom_command(TARGET ReaderTests POST_BUILD
	COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:ReaderTests>/translations"
	COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${qt_bin}/../translations/qtbase_ja.qm" "$<TARGET_FILE_DIR:ReaderTests>/translations/"
	VERBATIM
)
enable_testing()
add_test(NAME reader COMMAND ReaderTests -platform offscreen)

# おすすめの判定は画面を使わずに確認します。
add_executable(SourceTests sources_test.cpp ../../analysis/sources.cpp)
target_compile_features(SourceTests PRIVATE cxx_std_17)
target_compile_options(SourceTests PRIVATE /utf-8)
target_link_libraries(SourceTests PRIVATE Qt5::Core)
add_test(NAME sources COMMAND SourceTests)

add_executable(TextTests textthread_test.cpp ../../host/textthread.cpp ../../text.cpp)
target_compile_features(TextTests PRIVATE cxx_std_17)
target_compile_options(TextTests PRIVATE /utf-8)
target_compile_definitions(TextTests PRIVATE UNICODE _UNICODE)
target_include_directories(TextTests PRIVATE ../../include ../../host)
target_precompile_headers(TextTests PRIVATE ../../include/common.h)
add_test(NAME textthread COMMAND TextTests)

# 抽出用DLLの代わりに合成文を送り、接続から切断までの通信を確認します。
add_executable(HostTests host_test.cpp ../../host/host.cpp ../../host/hookcode.cpp ../../host/textthread.cpp ../../text.cpp)
target_compile_features(HostTests PRIVATE cxx_std_17)
target_compile_options(HostTests PRIVATE /utf-8)
target_compile_definitions(HostTests PRIVATE UNICODE _UNICODE)
target_include_directories(HostTests PRIVATE ../../include ../../host)
target_precompile_headers(HostTests PRIVATE ../../include/common.h)
add_test(NAME host COMMAND HostTests)
