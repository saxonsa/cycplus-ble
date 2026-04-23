QT      += core gui bluetooth widgets
CONFIG  += c++17
TARGET   = CycplusBLE
TEMPLATE = app

DEFINES += QT_DEPRECATED_WARNINGS

SOURCES += \
    src/main.cpp \
    src/MainWindow.cpp \
    src/BleManager.cpp

HEADERS += \
    src/MainWindow.h \
    src/BleManager.h

DESTDIR     = $$PWD/bin
OBJECTS_DIR = $$PWD/build/obj
MOC_DIR     = $$PWD/build/moc
RCC_DIR     = $$PWD/build/rcc
