from __future__ import annotations

from pathlib import Path
from typing import Optional

from PySide6.QtCore import Qt, Signal
from PySide6.QtGui import QFont
from PySide6.QtWidgets import (
    QFrame,
    QHBoxLayout,
    QLabel,
    QPlainTextEdit,
    QPushButton,
    QVBoxLayout,
    QWidget,
)

from .icons import icon_size, svg_icon


class CodeViewerWidget(QWidget):
    closed = Signal(str)

    def __init__(self, pane_id: str, file_path: str, parent: Optional[QWidget] = None) -> None:
        super().__init__(parent)
        self.pane_id = pane_id
        self.file_path = file_path
        self.setStyleSheet("background-color: #0b0b0d;")

        root = QVBoxLayout(self)
        root.setContentsMargins(0, 0, 0, 0)
        root.setSpacing(0)

        # Header tab + breadcrumb matching real Antigravity
        hdr = QFrame()
        hdr.setFixedHeight(34)
        hdr.setStyleSheet("background: rgba(20, 20, 23, 0.75); border-bottom: 1px solid rgba(255,255,255,0.06);")
        hl = QHBoxLayout(hdr)
        hl.setContentsMargins(12, 0, 8, 0)
        hl.setSpacing(8)

        p = Path(file_path)
        crumb = "  ›  ".join(p.parts[-5:]) if len(p.parts) > 5 else str(p)
        lbl = QLabel(crumb)
        lbl.setStyleSheet("color: #a1a1aa; font-size: 11.5px; border: none; background: transparent;")
        hl.addWidget(lbl)
        hl.addStretch()

        close_b = QPushButton()
        close_b.setIcon(svg_icon("x", "#a1a1aa", 13))
        close_b.setIconSize(icon_size(13))
        close_b.setFixedSize(24, 24)
        close_b.setCursor(Qt.CursorShape.PointingHandCursor)
        close_b.setStyleSheet("QPushButton { background: transparent; border: none; border-radius: 5px; } QPushButton:hover { background: rgba(255,255,255,0.08); }")
        close_b.clicked.connect(lambda: self.closed.emit(self.pane_id))
        hl.addWidget(close_b)
        root.addWidget(hdr)

        editor = QPlainTextEdit()
        editor.setReadOnly(True)
        editor.setFont(QFont("JetBrains Mono, Fira Code, Consolas, monospace", 10))
        editor.setStyleSheet(
            "QPlainTextEdit { background: #0b0b0d; color: #e4e4e7; border: none; padding: 12px 16px; }"
        )
        try:
            text = p.read_text(encoding="utf-8", errors="replace")
            lines = [f"{i + 1:>4}  {line}" for i, line in enumerate(text.splitlines())]
            editor.setPlainText("\n".join(lines))
        except Exception as exc:
            editor.setPlainText(f"Could not read file: {exc}")
        root.addWidget(editor, 1)
