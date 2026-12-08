QT += widgets
CONFIG += c++17
TEMPLATE = app
# Everyday builds require an explicit opt-in. Normal development uses Lab.
contains(CONFIG, stable) {
    TARGET = writer-todo
    DEFINES += MY_LIST_STABLE
} else {
    TARGET = writer-todo-lab
}
# Switching profiles must also recompile sources with the correct identity.
OBJECTS_DIR = .build/$$TARGET/obj
RCC_DIR = .build/$$TARGET/rcc

SOURCES += main.cpp
RESOURCES += resources.qrc

unix:!macx {
    target.path = /usr/local/bin
    INSTALLS += target
}
