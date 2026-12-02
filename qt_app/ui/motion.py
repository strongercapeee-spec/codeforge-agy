from __future__ import annotations

from dataclasses import dataclass
from typing import Callable, Optional

from PySide6.QtCore import (
    QEasingCurve,
    QPoint,
    QPropertyAnimation,
    QVariantAnimation,
    Qt,
)
from PySide6.QtGui import QColor, QEnterEvent
from PySide6.QtWidgets import (
    QApplication,
    QFrame,
    QGraphicsDropShadowEffect,
    QGraphicsOpacityEffect,
    QHBoxLayout,
    QLabel,
    QMenu,
    QPushButton,
    QVBoxLayout,
    QWidget,
)

from .icons import icon_size, svg_icon


def smooth_fade_in(widget: QWidget, duration: int = 180, start: float = 0.0, end: float = 1.0) -> None:
    """Apply a smooth OutCubic opacity fade-in to any widget."""
    effect = widget.graphicsEffect()
    if not isinstance(effect, QGraphicsOpacityEffect):
        effect = QGraphicsOpacityEffect(widget)
        widget.setGraphicsEffect(effect)
    effect.setOpacity(start)
    anim = QPropertyAnimation(effect, b"opacity", widget)
    anim.setDuration(duration)
    anim.setStartValue(start)
    anim.setEndValue(end)
    anim.setEasingCurve(QEasingCurve.Type.OutCubic)
    anim.start(QPropertyAnimation.DeletionPolicy.DeleteWhenStopped)


def animate_drawer_width(widget: QWidget, show: bool, target_width: int, duration: int = 220) -> None:
    """Smoothly expand or collapse a side panel using maximumWidth animation."""
    widget.setVisible(True)
    start_w = widget.width() if show else widget.maximumWidth()
    end_w = target_width if show else 0

    anim = QPropertyAnimation(widget, b"maximumWidth", widget)
    anim.setDuration(duration)
    anim.setStartValue(start_w)
    anim.setEndValue(end_w)
    anim.setEasingCurve(QEasingCurve.Type.OutCubic)
    if not show:
        anim.finished.connect(lambda: widget.setVisible(False))
    else:
        anim.finished.connect(lambda: widget.setFixedWidth(target_width))
    anim.start(QPropertyAnimation.DeletionPolicy.DeleteWhenStopped)


class GlassMenu(QMenu):
    """Compact frosted-glass popup menu with smooth fade-in on show."""

    def showEvent(self, event) -> None:  # noqa: N802
        super().showEvent(event)
        self.setWindowOpacity(0.0)
        anim = QPropertyAnimation(self, b"windowOpacity", self)
        anim.setDuration(130)
        anim.setStartValue(0.0)
        anim.setEndValue(1.0)
        anim.setEasingCurve(QEasingCurve.Type.OutCubic)
        anim.start(QPropertyAnimation.DeletionPolicy.DeleteWhenStopped)


class GlassButton(QPushButton):
    """Subtle frosted-glass pill/button with smooth hover & press color transitions."""

    def __init__(
        self,
        text: str = "",
        *,
        idle_alpha: float = 0.04,
        hover_alpha: float = 0.11,
        border_alpha: float = 0.08,
        radius: int = 8,
        padding: str = "5px 10px",
        text_color: str = "#d4d4d8",
        hover_text_color: str = "#ffffff",
        font_size: int = 12,
        font_weight: int = 500,
        align_left: bool = False,
        parent: Optional[QWidget] = None,
    ) -> None:
        super().__init__(text, parent)
        self._idle_alpha = idle_alpha
        self._hover_alpha = hover_alpha
        self._border_alpha = border_alpha
        self._radius = radius
        self._padding = padding
        self._text_color = text_color
        self._hover_text_color = hover_text_color
        self._font_size = font_size
        self._font_weight = font_weight
        self._align_left = align_left
        self._current_alpha = idle_alpha

        self.setCursor(Qt.CursorShape.PointingHandCursor)
        self._anim = QVariantAnimation(self)
        self._anim.setDuration(140)
        self._anim.setEasingCurve(QEasingCurve.Type.OutCubic)
        self._anim.valueChanged.connect(self._on_alpha_changed)
        self._apply_style(idle_alpha, hovered=False)

    def _on_alpha_changed(self, value: float) -> None:
        self._current_alpha = float(value)
        self._apply_style(self._current_alpha, hovered=(self._current_alpha > (self._idle_alpha + self._hover_alpha) / 2))

    def _apply_style(self, bg_alpha: float, hovered: bool) -> None:
        align = "text-align: left;" if self._align_left else ""
        tc = self._hover_text_color if hovered else self._text_color
        ba = min(0.18, self._border_alpha + (0.04 if hovered else 0.0))
        self.setStyleSheet(
            f"QPushButton {{"
            f"  background-color: rgba(255, 255, 255, {bg_alpha:.3f});"
            f"  color: {tc};"
            f"  border: 1px solid rgba(255, 255, 255, {ba:.3f});"
            f"  border-radius: {self._radius}px;"
            f"  padding: {self._padding};"
            f"  font-size: {self._font_size}px;"
            f"  font-weight: {self._font_weight};"
            f"  {align}"
            f"}}"
        )

    def enterEvent(self, event: QEnterEvent) -> None:
        super().enterEvent(event)
        self._anim.stop()
        self._anim.setStartValue(self._current_alpha)
        self._anim.setEndValue(self._hover_alpha)
        self._anim.start()

    def leaveEvent(self, event) -> None:  # noqa: N802
        super().leaveEvent(event)
        self._anim.stop()
        self._anim.setStartValue(self._current_alpha)
        self._anim.setEndValue(self._idle_alpha)
        self._anim.start()


@dataclass
class PopoverItem:
    label: str
    on_click: Optional[Callable[[], None]] = None
    checked: bool = False
    badge: str = ""
    icon: str = ""
    group_header: str = ""
    separator: bool = False


class GlassPopover(QFrame):
    """Custom Antigravity-style frosted glass dropdown with crisp vector checkmarks, badges, and smooth fade."""

    def __init__(self, items: list[PopoverItem], title: str = "", min_width: int = 230, parent: Optional[QWidget] = None) -> None:
        super().__init__(parent)
        self.setWindowFlags(Qt.WindowType.Popup | Qt.WindowType.FramelessWindowHint)
        self.setAttribute(Qt.WidgetAttribute.WA_TranslucentBackground)
        self.setAttribute(Qt.WidgetAttribute.WA_DeleteOnClose)

        outer = QVBoxLayout(self)
        outer.setContentsMargins(10, 10, 10, 10)

        card = QFrame()
        card.setMinimumWidth(min_width)
        card.setObjectName("GlassPopoverCard")
        card.setStyleSheet(
            "#GlassPopoverCard {"
            "  background-color: rgba(24, 24, 29, 0.96);"
            "  border: 1px solid rgba(255, 255, 255, 0.11);"
            "  border-radius: 12px;"
            "}"
        )
        shadow = QGraphicsDropShadowEffect(card)
        shadow.setBlurRadius(24)
        shadow.setOffset(0, 8)
        shadow.setColor(QColor(0, 0, 0, 155))
        card.setGraphicsEffect(shadow)

        vl = QVBoxLayout(card)
        vl.setContentsMargins(6, 6, 6, 6)
        vl.setSpacing(2)

        if title:
            t_lbl = QLabel(title)
            t_lbl.setStyleSheet(
                "color: #71717a; font-size: 10.5px; font-weight: 600; padding: 4px 10px 4px 10px; background: transparent; border: none;"
            )
            vl.addWidget(t_lbl)

        for it in items:
            if it.separator:
                sep = QFrame()
                sep.setFixedHeight(1)
                sep.setStyleSheet("background-color: rgba(255, 255, 255, 0.07); margin: 3px 6px; border: none;")
                vl.addWidget(sep)
                continue

            if it.group_header:
                gh = QLabel(it.group_header)
                gh.setStyleSheet(
                    "color: #71717a; font-size: 10px; font-weight: 600; letter-spacing: 0.6px; padding: 6px 10px 2px 10px; background: transparent; border: none;"
                )
                vl.addWidget(gh)
                continue

            row = QFrame()
            row.setCursor(Qt.CursorShape.PointingHandCursor)
            row.setObjectName("PopoverRow")
            bg_idle = "rgba(59, 130, 246, 0.14)" if it.checked else "transparent"
            bg_hover = "rgba(59, 130, 246, 0.22)" if it.checked else "rgba(255, 255, 255, 0.08)"
            row.setStyleSheet(
                f"#PopoverRow {{ background-color: {bg_idle}; border: none; border-radius: 8px; }}"
                f"#PopoverRow:hover {{ background-color: {bg_hover}; }}"
            )

            rl = QHBoxLayout(row)
            rl.setContentsMargins(10, 6, 10, 6)
            rl.setSpacing(8)

            if it.icon:
                ic = QLabel()
                ic.setPixmap(svg_icon(it.icon, "#a1a1aa", 14).pixmap(icon_size(14)))
                ic.setStyleSheet("background: transparent; border: none;")
                rl.addWidget(ic)

            lbl = QLabel(it.label)
            lbl.setStyleSheet(
                f"color: {'#ffffff' if it.checked else '#e4e4e7'}; font-size: 12.5px; font-weight: {'500' if it.checked else '400'}; background: transparent; border: none;"
            )
            rl.addWidget(lbl, 1)

            if it.badge:
                bd = QLabel(it.badge)
                bd.setStyleSheet(
                    "color: #71717a; background: rgba(255,255,255,0.06); border-radius: 5px; padding: 1px 6px; font-size: 10.5px; border: none;"
                )
                rl.addWidget(bd)

            if it.checked:
                chk = QLabel()
                chk.setPixmap(svg_icon("check", "#3b82f6", 14).pixmap(icon_size(14)))
                chk.setStyleSheet("background: transparent; border: none;")
                rl.addWidget(chk)

            def _on_press(ev, cb=it.on_click) -> None:
                if ev.button() == Qt.MouseButton.LeftButton:
                    self.close()
                    if cb:
                        cb()

            row.mousePressEvent = _on_press  # type: ignore[method-assign]
            vl.addWidget(row)

        outer.addWidget(card)
        self.adjustSize()

    def popup_at(self, anchor: QWidget, prefer_above: bool = True) -> None:
        self.adjustSize()
        sz = self.sizeHint()
        screen = QApplication.screenAt(anchor.mapToGlobal(QPoint(0, 0))) or QApplication.primaryScreen()
        avail = screen.availableGeometry() if screen else None

        pos = anchor.mapToGlobal(QPoint(-8, -sz.height() + 4)) if prefer_above else anchor.mapToGlobal(QPoint(-8, anchor.height() - 2))
        if avail:
            if pos.y() < avail.top():
                pos = anchor.mapToGlobal(QPoint(-8, anchor.height() - 2))
            if pos.y() + sz.height() > avail.bottom():
                pos.setY(max(avail.top(), avail.bottom() - sz.height()))
            if pos.x() + sz.width() > avail.right():
                pos.setX(max(avail.left(), avail.right() - sz.width()))
            if pos.x() < avail.left():
                pos.setX(avail.left())

        self.move(pos)
        self.setWindowOpacity(0.0)
        self.show()
        anim = QPropertyAnimation(self, b"windowOpacity", self)
        anim.setDuration(130)
        anim.setStartValue(0.0)
        anim.setEndValue(1.0)
        anim.setEasingCurve(QEasingCurve.Type.OutCubic)
        anim.start(QPropertyAnimation.DeletionPolicy.DeleteWhenStopped)
