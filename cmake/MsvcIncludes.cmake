# 日本語版MSVCの /showIncludes がUTF-8で出力した「メモ」をCMakeが
# CP932で読んだ場合、Ninjaはヘッダーの変更を追跡できません。
if(MSVC AND CMAKE_GENERATOR MATCHES "^Ninja" AND CMAKE_CL_SHOWINCLUDES_PREFIX MATCHES "^繝｡繝｢:")
    set(CMAKE_CL_SHOWINCLUDES_PREFIX "メモ: インクルード ファイル:  ")
endif()
