from __future__ import annotations

from PySide6.QtCore import QRectF, Qt
from PySide6.QtGui import QColor, QLinearGradient, QPainter, QPainterPath
from PySide6.QtWidgets import QWidget

ANTIGRAVITY_QSS = """
QWidget {
    background-color: #0b0b0d;
    color: #f4f4f5;
    font-family: "Inter", "Segoe UI", -apple-system, BlinkMacSystemFont, sans-serif;
    font-size: 13px;
}

QMenu {
    background-color: rgba(24, 24, 28, 0.96);
    color: #e4e4e7;
    border: 1px solid rgba(255, 255, 255, 0.11);
    border-radius: 10px;
    padding: 4px;
}
QMenu::item {
    padding: 5px 12px 5px 10px;
    border-radius: 6px;
    font-size: 12px;
}
QMenu::item:selected {
    background-color: rgba(255, 255, 255, 0.09);
    color: #ffffff;
}
QMenu::indicator {
    width: 14px;
    height: 14px;
    margin-left: 4px;
}
QMenu::separator {
    height: 1px;
    background: rgba(255, 255, 255, 0.08);
    margin: 4px 6px;
}

QScrollBar:vertical {
    background: transparent;
    width: 5px;
    margin: 2px 0;
}
QScrollBar::handle:vertical {
    background: rgba(255, 255, 255, 0.14);
    border-radius: 2px;
    min-height: 24px;
}
QScrollBar::handle:vertical:hover {
    background: rgba(255, 255, 255, 0.26);
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
    height: 0px;
}
QScrollBar:horizontal {
    background: transparent;
    height: 5px;
}
QScrollBar::handle:horizontal {
    background: rgba(255, 255, 255, 0.14);
    border-radius: 2px;
}
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {
    width: 0px;
}

QToolTip {
    background-color: rgba(24, 24, 28, 0.96);
    color: #f4f4f5;
    border: 1px solid rgba(255, 255, 255, 0.11);
    border-radius: 7px;
    padding: 4px 8px;
    font-size: 11px;
}
"""


class AntigravityLogoWidget(QWidget):
    """Vector Antigravity arch emblem matching the centered empty-state logo."""

    def __init__(self, size: int = 58, parent: QWidget | None = None) -> None:
        super().__init__(parent)
        self._size = size
        self.setFixedSize(size, size)
        self.setAttribute(Qt.WidgetAttribute.WA_TranslucentBackground)

    def paintEvent(self, event) -> None:  # noqa: N802
        painter = QPainter(self)
        painter.setRenderHint(QPainter.RenderHint.Antialiasing)
        s = float(self._size)
        painter.scale(s / 64.0, s / 64.0)

        path = QPainterPath()
        path.moveTo(32.0, 10.0)
        path.cubicTo(25.5, 10.0, 21.8, 16.4, 17.8, 29.2)
        path.cubicTo(14.5, 39.8, 11.2, 46.8, 8.2, 50.6)
        path.cubicTo(7.1, 52.0, 8.1, 53.6, 9.8, 53.3)
        path.cubicTo(15.4, 52.3, 20.6, 47.2, 24.4, 39.6)
        path.cubicTo(26.7, 35.0, 29.1, 32.8, 32.0, 32.8)
        path.cubicTo(34.9, 32.8, 37.3, 35.0, 39.6, 39.6)
        path.cubicTo(43.4, 47.2, 48.6, 52.3, 54.2, 53.3)
        path.cubicTo(55.9, 53.6, 56.9, 52.0, 55.8, 50.6)
        path.cubicTo(52.8, 46.8, 49.5, 39.8, 46.2, 29.2)
        path.cubicTo(42.2, 16.4, 38.5, 10.0, 32.0, 10.0)
        path.closeSubpath()

        grad = QLinearGradient(QRectF(0, 8, 0, 48).topLeft(), QRectF(0, 8, 0, 48).bottomLeft())
        grad.setColorAt(0.0, QColor("#3f3f46"))
        grad.setColorAt(0.55, QColor("#27272a"))
        grad.setColorAt(1.0, QColor("#18181b"))

        painter.fillPath(path, grad)
        painter.end()
