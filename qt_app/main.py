from __future__ import annotations

import sys
from pathlib import Path

from PySide6.QtWidgets import QApplication

# Allow running directly as `python3 qt_app/main.py`
if __package__ is None or __package__ == "":
    sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

from qt_app.core.backend import CodeForgeBackend
from qt_app.ui.main_window import AntigravityMainWindow
from qt_app.ui.theme import ANTIGRAVITY_QSS


def main() -> int:
    app = QApplication(sys.argv)
    app.setApplicationName("Antigravity")
    app.setStyleSheet(ANTIGRAVITY_QSS)

    backend = CodeForgeBackend()
    win = AntigravityMainWindow(backend)
    win.show()
    return app.exec()


if __name__ == "__main__":
    raise SystemExit(main())
