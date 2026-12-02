from __future__ import annotations

from typing import Optional

from PySide6.QtCore import Qt, Signal
from PySide6.QtWidgets import (
    QFrame,
    QHBoxLayout,
    QLabel,
    QLineEdit,
    QProgressBar,
    QPushButton,
    QScrollArea,
    QStackedWidget,
    QVBoxLayout,
    QWidget,
)

from ..core.models import AccountInfo, AgyDiscovery, ConversationSummary
from .icons import icon_size, svg_icon


class RightPanelWidget(QFrame):
    close_requested = Signal()
    refresh_weekly_requested = Signal()
    new_chat_requested = Signal(str)
    new_terminal_requested = Signal(str)
    open_conversation_requested = Signal(str, str)
    delete_conversation_requested = Signal(str, str)

    def __init__(self, parent: Optional[QWidget] = None) -> None:
        super().__init__(parent)
        self.setFixedWidth(360)
        self.setObjectName("RightPanel")
        self.setStyleSheet(
            "#RightPanel { background-color: #141416; border-left: 1px solid rgba(255,255,255,0.06); }"
        )
        self._accounts: list[AccountInfo] = []
        self._conversations: list[ConversationSummary] = []

        root = QVBoxLayout(self)
        root.setContentsMargins(0, 0, 0, 0)
        root.setSpacing(0)

        # Header Tabs
        hdr = QFrame()
        hdr.setFixedHeight(40)
        hdr.setStyleSheet("background: #141416; border-bottom: 1px solid rgba(255,255,255,0.06);")
        hl = QHBoxLayout(hdr)
        hl.setContentsMargins(10, 0, 8, 0)
        hl.setSpacing(4)

        self._tab_btns: dict[str, QPushButton] = {}
        for tid, label in [("dashboard", "Dashboard"), ("history", "History"), ("sessions", "Sessions")]:
            btn = QPushButton(label)
            btn.setCursor(Qt.CursorShape.PointingHandCursor)
            btn.clicked.connect(lambda _=False, t=tid: self.set_tab(t))
            self._tab_btns[tid] = btn
            hl.addWidget(btn)

        hl.addStretch()

        ref_btn = QPushButton()
        ref_btn.setIcon(svg_icon("refresh", "#a1a1aa", 13))
        ref_btn.setIconSize(icon_size(13))
        ref_btn.setFixedSize(26, 26)
        ref_btn.setToolTip("Weekly-Limits aktualisieren")
        ref_btn.setStyleSheet(
            "QPushButton { background: transparent; border: none; border-radius: 6px; }"
            "QPushButton:hover { background: rgba(255,255,255,0.07); }"
        )
        ref_btn.clicked.connect(self.refresh_weekly_requested.emit)
        hl.addWidget(ref_btn)

        close_btn = QPushButton()
        close_btn.setIcon(svg_icon("x", "#a1a1aa", 13))
        close_btn.setIconSize(icon_size(13))
        close_btn.setFixedSize(26, 26)
        close_btn.setStyleSheet(
            "QPushButton { background: transparent; border: none; border-radius: 6px; }"
            "QPushButton:hover { background: rgba(255,255,255,0.07); }"
        )
        close_btn.clicked.connect(self.close_requested.emit)
        hl.addWidget(close_btn)
        root.addWidget(hdr)

        self._stack = QStackedWidget()
        root.addWidget(self._stack, 1)

        # Tab 0: Dashboard
        dash_scroll = QScrollArea()
        dash_scroll.setWidgetResizable(True)
        dash_scroll.setFrameShape(QFrame.Shape.NoFrame)
        self._dash_host = QWidget()
        self._dash_layout = QVBoxLayout(self._dash_host)
        self._dash_layout.setContentsMargins(14, 14, 14, 14)
        self._dash_layout.setSpacing(12)
        dash_scroll.setWidget(self._dash_host)
        self._stack.addWidget(dash_scroll)

        # Tab 1: History Search
        hist_page = QWidget()
        hist_vl = QVBoxLayout(hist_page)
        hist_vl.setContentsMargins(12, 12, 12, 12)
        hist_vl.setSpacing(10)

        self._search_input = QLineEdit()
        self._search_input.setPlaceholderText("Search conversations...")
        self._search_input.setStyleSheet(
            "QLineEdit { background: #1f1f23; color: #f4f4f5; border: 1px solid rgba(255,255,255,0.08); border-radius: 8px; padding: 7px 10px; font-size: 12.5px; }"
            "QLineEdit:focus { border-color: #3b82f6; }"
        )
        self._search_input.textChanged.connect(self._rebuild_history)
        hist_vl.addWidget(self._search_input)

        hist_scroll = QScrollArea()
        hist_scroll.setWidgetResizable(True)
        hist_scroll.setFrameShape(QFrame.Shape.NoFrame)
        self._hist_host = QWidget()
        self._hist_layout = QVBoxLayout(self._hist_host)
        self._hist_layout.setContentsMargins(0, 0, 0, 0)
        self._hist_layout.setSpacing(6)
        hist_scroll.setWidget(self._hist_host)
        hist_vl.addWidget(hist_scroll, 1)
        self._stack.addWidget(hist_page)

        # Tab 2: Sessions / Automations
        sess_scroll = QScrollArea()
        sess_scroll.setWidgetResizable(True)
        sess_scroll.setFrameShape(QFrame.Shape.NoFrame)
        self._sess_host = QWidget()
        self._sess_layout = QVBoxLayout(self._sess_host)
        self._sess_layout.setContentsMargins(14, 14, 14, 14)
        self._sess_layout.setSpacing(10)
        sess_scroll.setWidget(self._sess_host)
        self._stack.addWidget(sess_scroll)

        self.set_tab("dashboard")

    def set_tab(self, tab: str) -> None:
        idx = {"dashboard": 0, "history": 1, "sessions": 2}.get(tab, 0)
        self._stack.setCurrentIndex(idx)
        for tid, btn in self._tab_btns.items():
            active = tid == tab
            btn.setStyleSheet(
                f"QPushButton {{ background: {'rgba(255,255,255,0.09)' if active else 'transparent'}; "
                f"color: {'#ffffff' if active else '#a1a1aa'}; border: none; border-radius: 6px; padding: 4px 10px; font-size: 12px; font-weight: 500; }}"
                "QPushButton:hover { color: #ffffff; }"
            )

    def refresh(
        self,
        accounts: list[AccountInfo],
        agy: AgyDiscovery,
        conversations: list[ConversationSummary],
        active_panes_info: list[str],
    ) -> None:
        self._accounts = accounts
        self._conversations = conversations

        # Rebuild Dashboard
        while self._dash_layout.count():
            it = self._dash_layout.takeAt(0)
            if it.widget():
                it.widget().deleteLater()

        status_lbl = QLabel(
            f"●  {'Antigravity CLI ready' if agy.found else 'agy CLI missing'}  ({agy.platform})"
        )
        status_lbl.setStyleSheet(
            f"color: {'#34d399' if agy.found else '#fbbf24'}; font-size: 12px; font-weight: 500;"
        )
        self._dash_layout.addWidget(status_lbl)

        for acc in accounts:
            card = QFrame()
            card.setStyleSheet(
                "QFrame { background: #18181b; border: 1px solid rgba(255,255,255,0.07); border-radius: 10px; }"
            )
            cl = QVBoxLayout(card)
            cl.setContentsMargins(12, 10, 12, 10)
            cl.setSpacing(6)

            top = QHBoxLayout()
            name_lbl = QLabel(acc.name)
            name_lbl.setStyleSheet("color: #f4f4f5; font-size: 13px; font-weight: 600; border: none;")
            top.addWidget(name_lbl)
            top.addStretch()

            chat_b = QPushButton("Chat")
            chat_b.setStyleSheet(
                "QPushButton { background: #3b82f6; color: #fff; border: none; border-radius: 5px; padding: 3px 8px; font-size: 11px; }"
                "QPushButton:hover { background: #2563eb; }"
            )
            chat_b.clicked.connect(lambda _=False, aid=acc.id: self.new_chat_requested.emit(aid))
            top.addWidget(chat_b)

            term_b = QPushButton("PTY")
            term_b.setStyleSheet(
                "QPushButton { background: #27272a; color: #e4e4e7; border: none; border-radius: 5px; padding: 3px 8px; font-size: 11px; }"
                "QPushButton:hover { background: #3f3f46; }"
            )
            term_b.clicked.connect(lambda _=False, aid=acc.id: self.new_terminal_requested.emit(aid))
            top.addWidget(term_b)
            cl.addLayout(top)

            email_lbl = QLabel(acc.email or ("Main profile" if acc.is_main else "Not logged in"))
            email_lbl.setStyleSheet("color: #71717a; font-size: 11px; border: none;")
            cl.addWidget(email_lbl)

            for item in acc.weekly.items:
                row = QHBoxLayout()
                g = QLabel(item.group)
                g.setFixedWidth(72)
                g.setStyleSheet("color: #a1a1aa; font-size: 11px; border: none;")
                row.addWidget(g)

                bar = QProgressBar()
                bar.setRange(0, 100)
                bar.setValue(item.percent)
                bar.setTextVisible(False)
                bar.setFixedHeight(6)
                bar.setStyleSheet(
                    "QProgressBar { background: rgba(255,255,255,0.08); border-radius: 3px; border: none; }"
                    "QProgressBar::chunk { background: #3b82f6; border-radius: 3px; }"
                )
                row.addWidget(bar, 1)

                pct = QLabel(f"{item.percent}%")
                pct.setFixedWidth(34)
                pct.setAlignment(Qt.AlignmentFlag.AlignRight)
                pct.setStyleSheet("color: #d4d4d8; font-family: monospace; font-size: 11px; border: none;")
                row.addWidget(pct)
                cl.addLayout(row)

            self._dash_layout.addWidget(card)

        self._dash_layout.addStretch()
        self._rebuild_history()

        # Rebuild Sessions
        while self._sess_layout.count():
            it = self._sess_layout.takeAt(0)
            if it.widget():
                it.widget().deleteLater()

        hdr = QLabel(f"Active Panes & Sessions ({len(active_panes_info)})")
        hdr.setStyleSheet("color: #e4e4e7; font-size: 13px; font-weight: 600;")
        self._sess_layout.addWidget(hdr)

        for info in active_panes_info:
            lbl = QLabel(f"●  {info}")
            lbl.setWordWrap(True)
            lbl.setStyleSheet(
                "background: #18181b; color: #d4d4d8; border: 1px solid rgba(255,255,255,0.07); border-radius: 8px; padding: 8px 10px; font-size: 12px;"
            )
            self._sess_layout.addWidget(lbl)

        self._sess_layout.addStretch()

    def _rebuild_history(self) -> None:
        while self._hist_layout.count():
            it = self._hist_layout.takeAt(0)
            if it.widget():
                it.widget().deleteLater()

        q = self._search_input.text().strip().lower()
        filtered = [
            c
            for c in self._conversations
            if not q or q in c.title.lower() or q in c.account_name.lower() or q in c.preview.lower()
        ]
        for conv in filtered[:60]:
            card = QFrame()
            card.setStyleSheet(
                "QFrame { background: #18181b; border: 1px solid rgba(255,255,255,0.06); border-radius: 8px; }"
                "QFrame:hover { border-color: rgba(255,255,255,0.14); }"
            )
            hl = QHBoxLayout(card)
            hl.setContentsMargins(10, 8, 8, 8)
            hl.setSpacing(6)

            open_btn = QPushButton(f"{conv.title}\n{conv.account_name} · {conv.step_count} steps")
            open_btn.setCursor(Qt.CursorShape.PointingHandCursor)
            open_btn.setStyleSheet(
                "QPushButton { background: transparent; color: #e4e4e7; border: none; text-align: left; font-size: 12px; }"
            )
            open_btn.clicked.connect(
                lambda _=False, aid=conv.account_id, cid=conv.conversation_id: self.open_conversation_requested.emit(aid, cid)
            )
            hl.addWidget(open_btn, 1)

            del_btn = QPushButton()
            del_btn.setIcon(svg_icon("trash", "#71717a", 13))
            del_btn.setIconSize(icon_size(13))
            del_btn.setFixedSize(24, 24)
            del_btn.setStyleSheet(
                "QPushButton { background: transparent; border: none; border-radius: 5px; }"
                "QPushButton:hover { background: rgba(239,68,68,0.2); }"
            )
            del_btn.clicked.connect(
                lambda _=False, aid=conv.account_id, cid=conv.conversation_id: self.delete_conversation_requested.emit(aid, cid)
            )
            hl.addWidget(del_btn)
            self._hist_layout.addWidget(card)

        self._hist_layout.addStretch()
