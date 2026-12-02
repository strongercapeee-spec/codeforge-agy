from __future__ import annotations

import time
from typing import Optional

from PySide6.QtCore import Qt, QTimer, Signal
from PySide6.QtWidgets import (
    QApplication,
    QFrame,
    QHBoxLayout,
    QLabel,
    QPushButton,
    QScrollArea,
    QStackedWidget,
    QTextBrowser,
    QVBoxLayout,
    QWidget,
)

from ..core.models import AccountInfo, AgyModelInfo, ChatTurn
from .composer import ComposerCard
from .icons import icon_size, svg_icon
from .motion import GlassButton, smooth_fade_in
from .theme import AntigravityLogoWidget


def _format_tokens(n: int) -> str:
    if not n:
        return "0"
    return f"{n / 1000:.1f}k" if n >= 1000 else str(n)


class _CollapsibleBlock(QFrame):
    def __init__(self, title: str, body: str, dot_color: str = "#3b82f6", parent: Optional[QWidget] = None) -> None:
        super().__init__(parent)
        self.setStyleSheet(
            "QFrame { background-color: rgba(255,255,255,0.025); border: 1px solid rgba(255,255,255,0.06); border-radius: 9px; }"
        )
        vl = QVBoxLayout(self)
        vl.setContentsMargins(10, 6, 10, 6)
        vl.setSpacing(4)

        self._expanded = False
        row = QHBoxLayout()
        row.setSpacing(8)
        dot = QFrame()
        dot.setFixedSize(6, 6)
        dot.setStyleSheet(f"background-color: {dot_color}; border-radius: 3px; border: none;")
        row.addWidget(dot)

        self._btn = QPushButton(title)
        self._btn.setIcon(svg_icon("chevron-right", "#71717a", 13))
        self._btn.setIconSize(icon_size(13))
        self._btn.setCursor(Qt.CursorShape.PointingHandCursor)
        self._btn.setStyleSheet(
            "QPushButton { background: transparent; color: #a1a1aa; border: none; text-align: left; font-family: monospace; font-size: 11.5px; }"
            "QPushButton:hover { color: #f4f4f5; }"
        )
        self._btn.clicked.connect(self._toggle)
        row.addWidget(self._btn, 1)
        vl.addLayout(row)

        self._body = QLabel(body.strip())
        self._body.setWordWrap(True)
        self._body.setTextInteractionFlags(Qt.TextInteractionFlag.TextSelectableByMouse)
        self._body.setStyleSheet("color: #a1a1aa; font-family: monospace; font-size: 11px; border: none; padding-left: 14px;")
        self._body.setVisible(False)
        vl.addWidget(self._body)

    def _toggle(self) -> None:
        self._expanded = not self._expanded
        self._body.setVisible(self._expanded)
        self._btn.setIcon(svg_icon("chevron-down" if self._expanded else "chevron-right", "#71717a", 13))


class ChatPaneWidget(QWidget):
    send_prompt = Signal(str, str)
    abort_turn = Signal(str)
    account_changed = Signal(str, str)
    cwd_changed = Signal(str, str)
    model_changed = Signal(str, str)
    effort_changed = Signal(str, str)
    mode_changed = Signal(str, str)
    open_terminal = Signal(str)
    open_file = Signal()
    slash_action = Signal(str, str)
    close_requested = Signal(str)
    delete_requested = Signal(str)
    split_requested = Signal(str)

    def __init__(
        self,
        pane_id: str,
        account_id: str,
        account_name: str,
        cwd: str,
        model: str,
        effort: str,
        mode: str,
        username: str,
        parent: Optional[QWidget] = None,
    ) -> None:
        super().__init__(parent)
        self.pane_id = pane_id
        self.account_id = account_id
        self.account_name = account_name
        self.cwd = cwd
        self.model = model
        self.effort = effort
        self.mode = mode
        self.conversation_id: Optional[str] = None
        self.agy_conversation_id: Optional[str] = None
        self.title = "New Conversation"
        self.turns: list[ChatTurn] = []
        self.active_turn_id: Optional[str] = None
        self._started_at: Optional[float] = None
        self._username = username

        self.setStyleSheet("background-color: #0b0b0d;")

        root = QVBoxLayout(self)
        root.setContentsMargins(0, 0, 0, 0)
        root.setSpacing(0)

        self._stack = QStackedWidget()
        root.addWidget(self._stack, 1)

        # Page 0: Centered Antigravity Welcome Screen
        welcome_page = QWidget()
        wl = QVBoxLayout(welcome_page)
        wl.setContentsMargins(24, 40, 24, 28)
        wl.addStretch(2)

        logo = AntigravityLogoWidget(58)
        wl.addWidget(logo, 0, Qt.AlignmentFlag.AlignCenter)

        self._greeting_lbl = QLabel(f"Hey {username or account_name}, what should we build today?")
        self._greeting_lbl.setAlignment(Qt.AlignmentFlag.AlignCenter)
        self._greeting_lbl.setStyleSheet(
            "color: #f4f4f5; font-size: 21px; font-weight: 400; margin-top: 14px; background: transparent;"
        )
        wl.addWidget(self._greeting_lbl)
        wl.addStretch(2)

        self._welcome_composer = ComposerCard()
        self._wire_composer(self._welcome_composer)
        wl.addWidget(self._welcome_composer, 0, Qt.AlignmentFlag.AlignHCenter)
        self._stack.addWidget(welcome_page)

        # Page 1: Active Chat Header + Transcript + Docked Composer
        chat_page = QWidget()
        cl = QVBoxLayout(chat_page)
        cl.setContentsMargins(0, 0, 0, 0)
        cl.setSpacing(0)

        # Subtle Conversation Title Bar (like real agy)
        chat_hdr = QFrame()
        chat_hdr.setFixedHeight(34)
        chat_hdr.setStyleSheet("background: rgba(20, 20, 23, 0.65); border-bottom: 1px solid rgba(255,255,255,0.05);")
        chl = QHBoxLayout(chat_hdr)
        chl.setContentsMargins(14, 0, 10, 0)
        chl.setSpacing(4)
        self._chat_title_lbl = QLabel(self.title)
        self._chat_title_lbl.setStyleSheet("color: #d4d4d8; font-size: 12.5px; font-weight: 500; border: none; background: transparent;")
        chl.addWidget(self._chat_title_lbl)
        chl.addStretch()

        self._split_btn = GlassButton(idle_alpha=0.0, hover_alpha=0.09, border_alpha=0.0, radius=6, padding="0px")
        self._split_btn.setIcon(svg_icon("columns", "#71717a", 13))
        self._split_btn.setIconSize(icon_size(13))
        self._split_btn.setFixedSize(24, 24)
        self._split_btn.setToolTip("2. Chat daneben oeffnen (max. 2)")
        self._split_btn.clicked.connect(lambda: self.split_requested.emit(self.pane_id))
        chl.addWidget(self._split_btn)

        del_btn = GlassButton(idle_alpha=0.0, hover_alpha=0.12, border_alpha=0.0, radius=6, padding="0px")
        del_btn.setIcon(svg_icon("trash", "#71717a", 13))
        del_btn.setIconSize(icon_size(13))
        del_btn.setFixedSize(24, 24)
        del_btn.setToolTip("Konversation loeschen")
        del_btn.clicked.connect(lambda: self.delete_requested.emit(self.pane_id))
        chl.addWidget(del_btn)

        close_btn = GlassButton(idle_alpha=0.0, hover_alpha=0.12, border_alpha=0.0, radius=6, padding="0px")
        close_btn.setIcon(svg_icon("x", "#71717a", 13))
        close_btn.setIconSize(icon_size(13))
        close_btn.setFixedSize(24, 24)
        close_btn.setToolTip("Pane schliessen")
        close_btn.clicked.connect(lambda: self.close_requested.emit(self.pane_id))
        chl.addWidget(close_btn)
        cl.addWidget(chat_hdr)

        self._scroll = QScrollArea()
        self._scroll.setWidgetResizable(True)
        self._scroll.setFrameShape(QFrame.Shape.NoFrame)
        self._scroll.setStyleSheet("background: #0b0b0d; border: none;")

        self._transcript_host = QWidget()
        self._transcript_host.setStyleSheet("background: #0b0b0d;")
        outer_hl = QHBoxLayout(self._transcript_host)
        outer_hl.setContentsMargins(24, 18, 24, 18)
        outer_hl.addStretch()

        self._transcript_col = QWidget()
        self._transcript_col.setMaximumWidth(720)
        self._transcript_col.setMinimumWidth(480)
        self._transcript_layout = QVBoxLayout(self._transcript_col)
        self._transcript_layout.setContentsMargins(0, 0, 0, 0)
        self._transcript_layout.setSpacing(16)
        self._transcript_layout.addStretch()
        outer_hl.addWidget(self._transcript_col, 1)
        outer_hl.addStretch()

        self._scroll.setWidget(self._transcript_host)
        cl.addWidget(self._scroll, 1)

        dock_wrap = QWidget()
        dock_wrap.setStyleSheet("background: #0b0b0d;")
        dl = QHBoxLayout(dock_wrap)
        dl.setContentsMargins(16, 4, 16, 16)
        dl.addStretch()
        self._chat_composer = ComposerCard()
        self._wire_composer(self._chat_composer)
        dl.addWidget(self._chat_composer, 0, Qt.AlignmentFlag.AlignHCenter)
        dl.addStretch()
        cl.addWidget(dock_wrap)

        self._stack.addWidget(chat_page)

        self._timer = QTimer(self)
        self._timer.setInterval(1000)
        self._timer.timeout.connect(self._tick_status)
        self._live_status_lbl: Optional[QLabel] = None

    def _wire_composer(self, comp: ComposerCard) -> None:
        comp.send_requested.connect(lambda p: self.send_prompt.emit(self.pane_id, p))
        comp.abort_requested.connect(lambda: self.abort_turn.emit(self.pane_id))
        comp.account_changed.connect(lambda aid: self.account_changed.emit(self.pane_id, aid))
        comp.cwd_changed.connect(lambda d: self.cwd_changed.emit(self.pane_id, d))
        comp.model_changed.connect(lambda m: self.model_changed.emit(self.pane_id, m))
        comp.effort_changed.connect(lambda e: self.effort_changed.emit(self.pane_id, e))
        comp.mode_changed.connect(lambda md: self.mode_changed.emit(self.pane_id, md))
        comp.open_terminal_requested.connect(lambda: self.open_terminal.emit(self.pane_id))
        comp.open_file_requested.connect(self.open_file.emit)
        comp.slash_action_requested.connect(lambda cmd: self.slash_action.emit(self.pane_id, cmd))

    def sync_controls(
        self,
        accounts: list[AccountInfo],
        models: list[AgyModelInfo],
        username: str,
        send_with_ctrl: bool,
    ) -> None:
        self._username = username
        self._greeting_lbl.setText(f"Hey {username or self.account_name}, what should we build today?")
        self._chat_title_lbl.setText(self.title)
        running = self.active_turn_id is not None
        for comp in (self._welcome_composer, self._chat_composer):
            comp.set_accounts(accounts, self.account_id)
            comp.set_cwd(self.cwd)
            comp.set_models(models, self.model)
            comp.set_effort(self.effort)
            comp.set_mode(self.mode)
            comp.set_send_with_ctrl(send_with_ctrl)
            comp.set_running(running)

    def render_turns(self) -> None:
        is_empty = len(self.turns) == 0 and self.active_turn_id is None
        self._stack.setCurrentIndex(0 if is_empty else 1)
        self._chat_title_lbl.setText(self.title)
        if is_empty:
            return

        while self._transcript_layout.count():
            item = self._transcript_layout.takeAt(0)
            if item.widget():
                item.widget().deleteLater()

        self._live_status_lbl = None
        for turn in self.turns:
            if turn.prompt:
                row = QHBoxLayout()
                row.addStretch()
                bubble = QLabel(turn.prompt)
                bubble.setWordWrap(True)
                bubble.setTextInteractionFlags(Qt.TextInteractionFlag.TextSelectableByMouse)
                bubble.setStyleSheet(
                    "background-color: rgba(34, 34, 39, 0.85); color: #f4f4f5; border: 1px solid rgba(255,255,255,0.07); "
                    "border-radius: 14px; padding: 9px 14px; font-size: 13px;"
                )
                row.addWidget(bubble)
                wrap = QWidget()
                wrap.setLayout(row)
                self._transcript_layout.addWidget(wrap)

            if turn.reasoning.strip():
                self._transcript_layout.addWidget(
                    _CollapsibleBlock("Thought process", turn.reasoning)
                )

            for tool in turn.tools:
                title = f"{tool.title} ({tool.status})"
                body = tool.output or tool.summary
                color = "#34d399" if tool.status == "done" else "#ef4444" if tool.status == "error" else "#3b82f6"
                self._transcript_layout.addWidget(_CollapsibleBlock(title, body, dot_color=color))

            if turn.response.strip():
                md = QTextBrowser()
                md.setOpenExternalLinks(True)
                md.setFrameShape(QFrame.Shape.NoFrame)
                md.setVerticalScrollBarPolicy(Qt.ScrollBarPolicy.ScrollBarAlwaysOff)
                md.setHorizontalScrollBarPolicy(Qt.ScrollBarPolicy.ScrollBarAlwaysOff)
                md.setStyleSheet(
                    "QTextBrowser { background: transparent; color: #e4e4e7; font-size: 13.5px; border: none; }"
                )
                md.setMarkdown(turn.response)
                md.document().setTextWidth(660)
                doc_h = int(md.document().size().height()) + 12
                md.setFixedHeight(max(28, doc_h))
                self._transcript_layout.addWidget(md)

                # Subtle action bar (Copy, ThumbsUp, ThumbsDown, stats)
                act_row = QHBoxLayout()
                act_row.setContentsMargins(0, 0, 0, 0)
                act_row.setSpacing(4)
                copy_b = GlassButton(idle_alpha=0.0, hover_alpha=0.09, border_alpha=0.0, radius=6, padding="0px")
                copy_b.setIcon(svg_icon("copy", "#71717a", 13))
                copy_b.setIconSize(icon_size(13))
                copy_b.setFixedSize(24, 24)
                copy_b.setToolTip("Copy response")
                copy_b.clicked.connect(lambda _=False, txt=turn.response: QApplication.clipboard().setText(txt))
                act_row.addWidget(copy_b)

                for iname in ("thumbs-up", "thumbs-down"):
                    ib = GlassButton(idle_alpha=0.0, hover_alpha=0.09, border_alpha=0.0, radius=6, padding="0px")
                    ib.setIcon(svg_icon(iname, "#71717a", 13))
                    ib.setIconSize(icon_size(13))
                    ib.setFixedSize(24, 24)
                    act_row.addWidget(ib)

                if turn.duration_secs > 0 or turn.output_tokens > 0:
                    meta = QLabel(f"Worked for {turn.duration_secs:.1f}s · ↓ {_format_tokens(turn.output_tokens)} tokens")
                    meta.setStyleSheet("color: #71717a; font-size: 11px; margin-left: 6px;")
                    act_row.addWidget(meta)

                act_row.addStretch()
                act_w = QWidget()
                act_w.setLayout(act_row)
                self._transcript_layout.addWidget(act_w)

            if turn.error:
                err_lbl = QLabel(turn.error)
                err_lbl.setWordWrap(True)
                err_lbl.setStyleSheet(
                    "background: rgba(239,68,68,0.1); color: #fca5a5; border: 1px solid rgba(239,68,68,0.3); "
                    "border-radius: 10px; padding: 8px 12px; font-size: 12px;"
                )
                self._transcript_layout.addWidget(err_lbl)

            if turn.status == "running":
                elapsed = int(time.monotonic() - self._started_at) if self._started_at else 0
                toks = _format_tokens(turn.output_tokens + turn.thinking_tokens)
                self._live_status_lbl = QLabel(f"Working... (esc to interrupt · {elapsed}s · ↓ {toks} tokens)")
                self._live_status_lbl.setStyleSheet("color: #60a5fa; font-family: monospace; font-size: 11.5px;")
                self._transcript_layout.addWidget(self._live_status_lbl)

        self._transcript_layout.addStretch()
        if self.turns and self.turns[-1].status == "running" and not self.turns[-1].response:
            smooth_fade_in(self._transcript_col, duration=150, start=0.85)
        QTimer.singleShot(20, lambda: self._scroll.verticalScrollBar().setValue(self._scroll.verticalScrollBar().maximum()))

    def start_live_timer(self) -> None:
        self._started_at = time.monotonic()
        self._timer.start()

    def stop_live_timer(self) -> None:
        self._timer.stop()
        self._started_at = None

    def _tick_status(self) -> None:
        if self._live_status_lbl and self._started_at is not None and self.turns:
            elapsed = int(time.monotonic() - self._started_at)
            turn = self.turns[-1]
            toks = _format_tokens(turn.output_tokens + turn.thinking_tokens)
            self._live_status_lbl.setText(f"Working... (esc to interrupt · {elapsed}s · ↓ {toks} tokens)")
