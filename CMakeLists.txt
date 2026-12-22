cmake_minimum_required(VERSION 3.16)

# 版の番号はここだけで決めます。情報画面と実行ファイルの詳細にも使います。
project(MojiChan VERSION 1.0.0)

if (NOT MSVC)
	message(FATAL_ERROR "MojiChanのビルドにはMSVCが必要です。")
endif()

set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
include(MsvcIncludes)

add_compile_options(
  /std:c++17
  /MP
  /wd4018 # signed/unsigned mismatch
  /utf-8
  /DUNICODE # config.pri
  /D_UNICODE
)

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
	set(MOJICHAN_ARCH x64)
else()
	set(MOJICHAN_ARCH x86)
endif()
set(CMAKE_FINAL_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/builds/MojiChan/${CMAKE_BUILD_TYPE}_${MOJICHAN_ARCH}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY $<1:${CMAKE_FINAL_OUTPUT_DIRECTORY}>)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY $<1:${CMAKE_FINAL_OUTPUT_DIRECTORY}>)

include_directories(include)
# textは抽出用DLLにも組み込みます。DLLは実行時ライブラリの種類が違うため、共通ヘッダーを混ぜません。
add_library(text STATIC text.cpp)
add_library(pch STATIC text.cpp)
target_precompile_headers(pch PRIVATE include/common.h)
include(QtUtils)

link_libraries(text)

add_subdirectory(host)
add_subdirectory(texthook)
add_subdirectory(GUI)
