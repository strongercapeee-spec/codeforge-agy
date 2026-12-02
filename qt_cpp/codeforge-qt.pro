QT += core gui widgets svg network
CONFIG += c++20 release
TARGET = codeforge-qt

SOURCES += \
    src/main.cpp \
    src/backend.cpp \
    src/composer.cpp \
    src/chat_pane.cpp \
    src/sidebar.cpp \
    src/settings_dialog.cpp \
    src/browser_pane.cpp \
    src/main_window.cpp

HEADERS += \
    src/models.hpp \
    src/backend.hpp \
    src/icons.hpp \
    src/motion.hpp \
    src/composer.hpp \
    src/chat_pane.hpp \
    src/sidebar.hpp \
    src/settings_dialog.hpp \
    src/login_dialog.hpp \
    src/setup_dialog.hpp \
    src/browser_pane.hpp \
    src/main_window.hpp
