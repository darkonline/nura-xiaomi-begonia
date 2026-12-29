# SPDX-License-Identifier: GPL-2.0
# FM radio for the Xiaomi Redmi Note 8 Pro (begonia): Kirigami (Qt Quick)
# application over fm_tool of begonia-support.
cmake_minimum_required(VERSION 3.20)
project(begonia-fm-radio VERSION 1.0.0 LANGUAGES CXX)

find_package(ECM 6.0 REQUIRED NO_MODULE)
list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
include(KDEInstallDirs)
include(KDECMakeSettings)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.6 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Widgets)
find_package(KF6 6.8 REQUIRED COMPONENTS I18n DBusAddons)

add_executable(begonia-fm-radio
	src/main.cpp
	src/backend.h
	src/mtkbackend.cpp src/mtkbackend.h
	src/proc.cpp src/proc.h
	src/psname.cpp src/psname.h
	src/radio.cpp src/radio.h
	src/spectrum.cpp src/spectrum.h
	src/stationmodel.cpp src/stationmodel.h
)
qt_add_resources(begonia-fm-radio qml PREFIX / FILES qml/Main.qml qml/Spectrum.qml)
target_compile_definitions(begonia-fm-radio PRIVATE
	TRANSLATION_DOMAIN="begonia-fm-radio"
	APP_VERSION="${PROJECT_VERSION}")
target_compile_options(begonia-fm-radio PRIVATE -Wall -Wextra)
target_link_libraries(begonia-fm-radio PRIVATE
	Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Widgets
	KF6::I18n KF6::I18nQml KF6::DBusAddons)

install(TARGETS begonia-fm-radio ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
install(FILES org.begonia.FmRadio.desktop DESTINATION ${KDE_INSTALL_APPDIR})
install(FILES org.begonia.FmRadio.svg DESTINATION ${KDE_INSTALL_FULL_ICONDIR}/hicolor/scalable/apps)
ki18n_install(po)
