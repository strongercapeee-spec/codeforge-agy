from __future__ import annotations

from pathlib import Path
from typing import Optional

from PySide6.QtCore import Qt, Signal
from PySide6.QtGui import QColor, QKeyEvent
from PySide6.QtWidgets import (
    QFileDialog,
    QFrame,
    QGraphicsDropShadowEffect,
    QHBoxLayout,
    QMenu,
    QPushButton,
    QTextEdit,
    QVBoxLayout,
    QWidget,
)

from ..core.models import AccountInfo, AgyModelInfo
from .icons import icon_size, svg_icon
from .motion import GlassButton, GlassPopover, PopoverItem


class _ComposerTextEdit(QTextEdit):
    submit_requested = Signal()
    cycle_mode_requested = Signal()

    def __init__(self, send_with_ctrl: bool = False, parent: Optional[QWidget] = None) -> None:
        super().__init__(parent)
        self.send_with_ctrl = send_with_ctrl
        self.setAcceptRichText(False)
        self.setPlaceholderText("Ask anything, @ to mention, / for actions")
        self.setFixedHeight(28)
        self.setStyleSheet(
            "QTextEdit { background: transparent; color: #f4f4f5; border: none; font-size: 13px; padding: 2px 0; }"
        )
        self.document().contentsChanged.connect(self._adjust_height)

    def _adjust_height(self) -> None:
        doc_h = int(self.document().size().height()) + 6
        self.setFixedHeight(max(28, min(132, doc_h)))

    def keyPressEvent(self, event: QKeyEvent) -> None:
        if event.key() == Qt.Key.Key_Tab and (event.modifiers() & Qt.KeyboardModifier.ShiftModifier):
            self.cycle_mode_requested.emit()
            return
        if event.key() in (Qt.Key.Key_Return, Qt.Key.Key_Enter):
            has_shift = bool(event.modifiers() & Qt.KeyboardModifier.ShiftModifier)
            has_ctrl = bool(event.modifiers() & Qt.KeyboardModifier.ControlModifier)
            if (self.send_with_ctrl and has_ctrl) or (not self.send_with_ctrl and not has_shift):
                self.submit_requested.emit()
                return
        super().keyPressEvent(event)


class ComposerCard(QFrame):
    send_requested = Signal(str)
    abort_requested = Signal()
    account_changed = Signal(str)
    cwd_changed = Signal(str)
    model_changed = Signal(str)
    effort_changed = Signal(str)
    mode_changed = Signal(str)
    open_terminal_requested = Signal()
    open_file_requested = Signal()
    slash_action_requested = Signal(str)

    MODES = [
        ("accept-edits", "Default"),
        ("auto", "Turbo"),
        ("plan", "Plan"),
        ("bypass", "Bypass"),
    ]
    EFFORTS = [
        ("low", "Low"),
        ("medium", "Medium"),
        ("high", "High"),
        ("xhigh", "XHigh"),
        ("max", "Max"),
    ]

    def __init__(self, parent: Optional[QWidget] = None) -> None:
        super().__init__(parent)
        self._running = False
        self._accounts: list[AccountInfo] = []
        self._models: list[AgyModelInfo] = []
        self._account_id = "-"
        self._cwd = str(Path.home())
        self._model_id = "gemini-4-hydrogen-medium"
        self._effort = "medium"
        self._mode = "accept-edits"

        self.setMinimumWidth(560)
        self.setMaximumWidth(660)
        self.setObjectName("ComposerOuter")
        self.setStyleSheet(
            "#ComposerOuter {"
            "  background-color: rgba(25, 25, 29, 0.85);"
            "  border: 1px solid rgba(255, 255, 255, 0.09);"
            "  border-radius: 15px;"
            "}"
        )

        shadow = QGraphicsDropShadowEffect(self)
        shadow.setBlurRadius(28)
        shadow.setOffset(0, 8)
        shadow.setColor(QColor(0, 0, 0, 130))
        self.setGraphicsEffect(shadow)

        outer = QVBoxLayout(self)
        outer.setContentsMargins(6, 5, 6, 6)
        outer.setSpacing(4)

        # Top context row: Monitor + Account v | Folder v | Effort v
        top_row = QHBoxLayout()
        top_row.setContentsMargins(8, 1, 8, 1)
        top_row.setSpacing(8)

        self._account_btn = self._ghost_pill("This Computer", "monitor")
        self._account_btn.clicked.connect(self._show_account_menu)
        top_row.addWidget(self._account_btn)

        self._cwd_btn = self._ghost_pill("No Project")
        self._cwd_btn.clicked.connect(self._pick_cwd)
        top_row.addWidget(self._cwd_btn)

        top_row.addStretch()

        self._effort_btn = self._ghost_pill("Medium")
        self._effort_btn.clicked.connect(self._show_effort_menu)
        top_row.addWidget(self._effort_btn)
        outer.addLayout(top_row)

        # Inner frosted glass input box
        inner_frame = QFrame()
        inner_frame.setObjectName("ComposerInner")
        inner_frame.setStyleSheet(
            "#ComposerInner {"
            "  background-color: rgba(34, 34, 39, 0.82);"
            "  border: 1px solid rgba(255, 255, 255, 0.06);"
            "  border-radius: 11px;"
            "}"
        )
        inner = QVBoxLayout(inner_frame)
        inner.setContentsMargins(12, 8, 10, 8)
        inner.setSpacing(6)

        self._editor = _ComposerTextEdit()
        self._editor.submit_requested.connect(self._on_submit)
        self._editor.cycle_mode_requested.connect(self._cycle_mode)
        self._editor.textChanged.connect(self._update_send_state)
        inner.addWidget(self._editor)

        bottom_row = QHBoxLayout()
        bottom_row.setContentsMargins(0, 0, 0, 0)
        bottom_row.setSpacing(4)

        plus_btn = GlassButton(
            idle_alpha=0.0,
            hover_alpha=0.09,
            border_alpha=0.0,
            radius=7,
            padding="0px",
        )
        plus_btn.setIcon(svg_icon("plus", "#a1a1aa", 14))
        plus_btn.setIconSize(icon_size(14))
        plus_btn.setFixedSize(26, 26)
        plus_btn.setToolTip("Aktionen & Slash-Befehle")
        plus_btn.clicked.connect(self._show_plus_menu)
        bottom_row.addWidget(plus_btn)

        self._model_btn = self._ghost_pill("Gemini 4 Hydrogen Medium", color="#d4d4d8")
        self._model_btn.clicked.connect(self._show_model_menu)
        bottom_row.addWidget(self._model_btn)

        bottom_row.addStretch()

        self._mode_btn = self._ghost_pill("Default", "lock")
        self._mode_btn.setToolTip("Berechtigungsmodus wechseln (Shift+Tab)")
        self._mode_btn.clicked.connect(self._show_mode_menu)
        bottom_row.addWidget(self._mode_btn)

        mic_btn = GlassButton(
            idle_alpha=0.0,
            hover_alpha=0.09,
            border_alpha=0.0,
            radius=7,
            padding="0px",
        )
        mic_btn.setIcon(svg_icon("mic", "#71717a", 14))
        mic_btn.setIconSize(icon_size(14))
        mic_btn.setFixedSize(26, 26)
        mic_btn.setToolTip("Voice / Dictation")
        bottom_row.addWidget(mic_btn)

        self._send_btn = QPushButton()
        self._send_btn.setFixedSize(26, 26)
        self._send_btn.setCursor(Qt.CursorShape.PointingHandCursor)
        self._send_btn.clicked.connect(self._on_send_or_abort)
        bottom_row.addWidget(self._send_btn)

        inner.addLayout(bottom_row)
        outer.addWidget(inner_frame)
        self._update_send_state()

    def _ghost_pill(self, text: str, icon_name: Optional[str] = None, color: str = "#a1a1aa") -> QPushButton:
        b = GlassButton(
            f"{text}  ▾",
            idle_alpha=0.0,
            hover_alpha=0.075,
            border_alpha=0.0,
            radius=7,
            padding="3px 8px",
            text_color=color,
            hover_text_color="#f4f4f5",
            font_size=12,
            font_weight=400,
        )
        if icon_name:
            b.setIcon(svg_icon(icon_name, color, 13))
            b.setIconSize(icon_size(13))
        return b

    def set_send_with_ctrl(self, enabled: bool) -> None:
        self._editor.send_with_ctrl = enabled

    def set_accounts(self, accounts: list[AccountInfo], current_id: str) -> None:
        self._accounts = accounts
        self._account_id = current_id
        acc = next((a for a in accounts if a.id == current_id), None)
        label = acc.name if acc else "This Computer"
        self._account_btn.setText(f"{label}  ▾")

    def set_cwd(self, cwd: str) -> None:
        self._cwd = cwd
        name = Path(cwd).name or cwd or "No Project"
        self._cwd_btn.setText(f"{name}  ▾")
        self._cwd_btn.setToolTip(cwd)

    def set_models(self, models: list[AgyModelInfo], current_model: str) -> None:
        self._models = models
        self._model_id = current_model
        found = next((m.label for m in models if m.id == current_model), current_model)
        self._model_btn.setText(f"{found}  ▾")

    def set_effort(self, effort: str) -> None:
        self._effort = effort
        label = next((lbl for eid, lbl in self.EFFORTS if eid == effort), "Medium")
        self._effort_btn.setText(f"{label}  ▾")

    def set_mode(self, mode: str) -> None:
        self._mode = mode
        label = next((lbl for mid, lbl in self.MODES if mid == mode), "Default")
        self._mode_btn.setText(f"{label}  ▾")

    def set_running(self, running: bool) -> None:
        self._running = running
        self._update_send_state()

    def focus_input(self) -> None:
        self._editor.setFocus()

    def _update_send_state(self) -> None:
        if self._running:
            self._send_btn.setEnabled(True)
            self._send_btn.setIcon(svg_icon("circle-stop", "#ffffff", 13))
            self._send_btn.setIconSize(icon_size(13))
            self._send_btn.setStyleSheet(
                "QPushButton { background-color: #ef4444; border: none; border-radius: 13px; }"
                "QPushButton:hover { background-color: #dc2626; }"
            )
            return

        has_text = bool(self._editor.toPlainText().strip())
        self._send_btn.setEnabled(has_text)
        self._send_btn.setIcon(svg_icon("arrow-right", "#ffffff" if has_text else "#71717a", 14))
        self._send_btn.setIconSize(icon_size(14))
        if has_text:
            self._send_btn.setStyleSheet(
                "QPushButton { background-color: #3b82f6; border: none; border-radius: 13px; }"
                "QPushButton:hover { background-color: #2563eb; }"
            )
        else:
            self._send_btn.setStyleSheet(
                "QPushButton { background-color: rgba(255,255,255,0.08); border: none; border-radius: 13px; }"
            )

    def _on_submit(self) -> None:
        if self._running:
            return
        text = self._editor.toPlainText().strip()
        if not text:
            return
        if text.startswith("/"):
            cmd = text.split()[0].lower()
            if cmd in ("/new", "/terminal", "/settings", "/clear", "/usage", "/grid"):
                self._editor.clear()
                self.slash_action_requested.emit(cmd)
                return
        self._editor.clear()
        self.send_requested.emit(text)

    def _on_send_or_abort(self) -> None:
        if self._running:
            self.abort_requested.emit()
        else:
            self._on_submit()

    def _cycle_mode(self) -> None:
        ids = [m[0] for m in self.MODES]
        idx = ids.index(self._mode) if self._mode in ids else 0
        next_id = ids[(idx + 1) % len(ids)]
        self.set_mode(next_id)
        self.mode_changed.emit(next_id)

    def _pick_cwd(self) -> None:
        chosen = QFileDialog.getExistingDirectory(self, "Projektordner waehlen", self._cwd)
        if chosen:
            self.set_cwd(chosen)
            self.cwd_changed.emit(chosen)

    def _show_account_menu(self) -> None:
        items = [
            PopoverItem(
                label=acc.name,
                badge=acc.email or ("Main" if acc.is_main else ""),
                checked=(acc.id == self._account_id),
                icon="monitor",
                on_click=lambda aid=acc.id: self._select_account(aid),
            )
            for acc in self._accounts
        ]
        pop = GlassPopover(items, title="Account", min_width=240, parent=self)
        pop.popup_at(self._account_btn, prefer_above=True)

    def _select_account(self, account_id: str) -> None:
        self._account_id = account_id
        self.set_accounts(self._accounts, account_id)
        self.account_changed.emit(account_id)

    def _show_model_menu(self) -> None:
        items: list[PopoverItem] = []
        last_group = None
        for m in self._models:
            grp = (m.group or "Models").upper()
            if grp != last_group:
                items.append(PopoverItem(label="", group_header=grp))
                last_group = grp
            items.append(
                PopoverItem(
                    label=m.label,
                    checked=(m.id == self._model_id),
                    on_click=lambda mid=m.id: (self.set_models(self._models, mid), self.model_changed.emit(mid)),
                )
            )
        pop = GlassPopover(items, min_width=250, parent=self)
        pop.popup_at(self._model_btn, prefer_above=True)

    def _show_effort_menu(self) -> None:
        items = [
            PopoverItem(
                label=elabel,
                checked=(eid == self._effort),
                on_click=lambda e=eid: (self.set_effort(e), self.effort_changed.emit(e)),
            )
            for eid, elabel in self.EFFORTS
        ]
        pop = GlassPopover(items, title="Reasoning Effort", min_width=175, parent=self)
        pop.popup_at(self._effort_btn, prefer_above=True)

    def _show_mode_menu(self) -> None:
        descs = {
            "accept-edits": "Ask for edits",
            "auto": "Fast",
            "plan": "Read-only",
            "bypass": "No prompts",
        }
        items = [
            PopoverItem(
                label=mlabel,
                badge=descs.get(mid, ""),
                checked=(mid == self._mode),
                icon="lock",
                on_click=lambda m=mid: (self.set_mode(m), self.mode_changed.emit(m)),
            )
            for mid, mlabel in self.MODES
        ]
        pop = GlassPopover(items, title="Permission Mode", min_width=220, parent=self)
        pop.popup_at(self._mode_btn, prefer_above=True)

    def _show_plus_menu(self) -> None:
        items = [
            PopoverItem(label="Open Interactive Terminal", badge="PTY", icon="terminal", on_click=self.open_terminal_requested.emit),
            PopoverItem(label="Open File in Code Viewer", icon="file-code", on_click=self.open_file_requested.emit),
            PopoverItem(label="Choose Project Folder", icon="folder", on_click=self._pick_cwd),
            PopoverItem(label="", separator=True),
            PopoverItem(label="New Conversation", badge="/new", icon="plus", on_click=lambda: self.slash_action_requested.emit("/new")),
            PopoverItem(label="Refresh Weekly Limits", badge="/usage", icon="refresh", on_click=lambda: self.slash_action_requested.emit("/usage")),
            PopoverItem(label="Open Settings", badge="/settings", icon="settings", on_click=lambda: self.slash_action_requested.emit("/settings")),
        ]
        pop = GlassPopover(items, min_width=250, parent=self)
        pop.popup_at(self, prefer_above=True)
