# SPDX-License-Identifier: GPL-2.0
# Neural Camera for the Xiaomi Redmi Note 8 Pro (begonia): what the camera
# sees, recognised by a neural network on the VPU (MediaTek APU) or on the
# CPU, to compare. Kirigami application; the network runs in begonia-npud
# (tflite_serve in the NeuroPilot chroot of begonia-npu).
cmake_minimum_required(VERSION 3.20)
project(begonia-neural-camera VERSION 1.0.0 LANGUAGES CXX)

find_package(ECM 6.0 REQUIRED NO_MODULE)
list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
include(KDEInstallDirs)
include(KDECMakeSettings)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.6 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Multimedia Widgets)
find_package(KF6 6.8 REQUIRED COMPONENTS I18n CoreAddons ColorScheme)
find_package(PkgConfig REQUIRED)
pkg_check_modules(GST REQUIRED IMPORTED_TARGET gstreamer-1.0 gstreamer-app-1.0 gstreamer-video-1.0)

add_executable(begonia-neural-camera
	src/main.cpp
	src/camerasource.cpp src/camerasource.h
	src/recognizer.cpp src/recognizer.h
	src/theme.cpp src/theme.h
)
qt_add_resources(begonia-neural-camera qml PREFIX / FILES qml/Main.qml)
target_compile_definitions(begonia-neural-camera PRIVATE
	TRANSLATION_DOMAIN="begonia-neural-camera"
	APP_VERSION="${PROJECT_VERSION}")
target_compile_options(begonia-neural-camera PRIVATE -Wall -Wextra)
target_link_libraries(begonia-neural-camera PRIVATE
	Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Multimedia Qt6::Widgets
	KF6::I18n KF6::I18nQml KF6::CoreAddons KF6::ColorScheme PkgConfig::GST)

install(TARGETS begonia-neural-camera ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
install(FILES org.begonia.NeuralCamera.desktop DESTINATION ${KDE_INSTALL_APPDIR})
install(FILES org.begonia.NeuralCamera.metainfo.xml DESTINATION ${KDE_INSTALL_METAINFODIR})
install(FILES org.begonia.NeuralCamera.svg DESTINATION ${KDE_INSTALL_FULL_ICONDIR}/hicolor/scalable/apps)
ki18n_install(po)
