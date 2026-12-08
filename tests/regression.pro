QT += widgets testlib
CONFIG += c++17 console
CONFIG -= app_bundle
TEMPLATE = app
TARGET = regression
contains(CONFIG, stable) {
    DEFINES += MY_LIST_STABLE
    OBJECTS_DIR = .build/stable/obj
} else {
    OBJECTS_DIR = .build/lab/obj
}
SOURCES += regression.cpp
RESOURCES += ../resources.qrc
