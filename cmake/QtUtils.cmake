# Qt5_DIRやCMAKE_PREFIX_PATHが指定されたときは、CMake標準の検索順を優先する。
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(_qt_kit msvc2017_64)
else()
    set(_qt_kit msvc2017)
endif()

set(_qt_locations)
if(QT_ROOT)
    list(APPEND _qt_locations "${QT_ROOT}/5.13.2/${_qt_kit}")
endif()
list(APPEND _qt_locations
    "${CMAKE_SOURCE_DIR}/out/Qt/5.13.2/${_qt_kit}"
    "C:/Qt/5.13.2/${_qt_kit}"
)

find_package(Qt5 5.13 CONFIG REQUIRED COMPONENTS Core Widgets WinExtras
    PATHS ${_qt_locations})
set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_AUTOUIC ON)

# 使用中のQtと同じキットの配布ツールを使う。
get_target_property(_qt_qmake Qt5::qmake IMPORTED_LOCATION)
get_filename_component(_qt_bin "${_qt_qmake}" DIRECTORY)
get_filename_component(qt5_install_prefix "${_qt_bin}" DIRECTORY)
if(NOT TARGET Qt5::windeployqt)
    if(NOT EXISTS "${_qt_bin}/windeployqt.exe")
        message(FATAL_ERROR "Qtの配布ツールが見つかりません: ${_qt_bin}/windeployqt.exe")
    endif()
    add_executable(Qt5::windeployqt IMPORTED)
    set_target_properties(Qt5::windeployqt PROPERTIES IMPORTED_LOCATION "${_qt_bin}/windeployqt.exe")
endif()
