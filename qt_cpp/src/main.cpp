#include "backend.hpp"
#include "main_window.hpp"
#include <QApplication>
#include <QCoreApplication>
#include <QFileInfo>
#include <QIcon>

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("Antigravity");

    const QString appDir = QCoreApplication::applicationDirPath();
    const QString localIcon = appDir + "/../../qt_app/assets/antigravity.png";
    if (QFileInfo::exists(localIcon)) {
        app.setWindowIcon(QIcon(localIcon));
    } else if (QFileInfo::exists("/usr/share/pixmaps/antigravity.png")) {
        app.setWindowIcon(QIcon("/usr/share/pixmaps/antigravity.png"));
    }
    app.setStyleSheet(R"(
        QWidget {
            background-color: #0b0b0d;
            color: #f4f4f5;
            font-family: "Inter", "Segoe UI", -apple-system, BlinkMacSystemFont, sans-serif;
            font-size: 13px;
        }
        QScrollBar:vertical { background: transparent; width: 5px; margin: 2px 0; }
        QScrollBar::handle:vertical { background: rgba(255,255,255,0.14); border-radius: 2px; min-height: 24px; }
        QScrollBar::handle:vertical:hover { background: rgba(255,255,255,0.26); }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0px; }
        QScrollBar:horizontal { background: transparent; height: 5px; }
        QScrollBar::handle:horizontal { background: rgba(255,255,255,0.14); border-radius: 2px; }
        QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0px; }
        QToolTip {
            background-color: rgba(24, 24, 29, 0.96);
            color: #f4f4f5;
            border: 1px solid rgba(255, 255, 255, 0.12);
            border-radius: 8px;
            padding: 4px 8px;
            font-size: 11px;
        }
    )");

    CodeForgeBackend backend;
    AntigravityMainWindow win(&backend);
    win.show();
    return app.exec();
}
