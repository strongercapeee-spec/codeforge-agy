from __future__ import annotations

import time
from typing import Optional

from PySide6.QtCore import Qt, Signal
from PySide6.QtWidgets import (
    QFrame,
    QHBoxLayout,
    QLabel,
    QMenu,
    QPushButton,
    QScrollArea,
    QVBoxLayout,
    QWidget,
)

from ..core.models import AccountInfo, ConversationSummary
from .icons import icon_size, svg_icon
from .motion import GlassButton, GlassMenu


def format_rel_short(ts_ms: int) -> str:
    if not ts_ms:
        return ""
    diff = max(0, int(time.time()) - int(ts_ms // 1000))
    if diff < 60:
        return f"{diff}s"
    mins = diff // 60
    if mins < 60:
        return f"{mins}m"
    hrs = mins // 60
    if hrs < 24:
        return f"{hrs}h"
    return f"{hrs // 24}d"


class AntigravitySidebar(QFrame):
    new_conversation_requested = Signal()
    automations_requested = Signal()
    customizations_requested = Signal()
    settings_requested = Signal()
    add_account_requested = Signal()
    filter_requested = Signal()

    start_chat_for_account = Signal(str)
    start_terminal_for_account = Signal(str)
    rename_account_requested = Signal(str)
    logout_account_requested = Signal(str)
    delete_account_requested = Signal(str)
    open_conversation_requested = Signal(str, str)
    delete_conversation_requested = Signal(str, str)
    toggle_pin_requested = Signal(str)

    def __init__(self, parent: Optional[QWidget] = None) -> None:
        super().__init__(parent)
        self.setFixedWidth(246)
        self.setObjectName("LeftSidebar")
        self.setStyleSheet(
            "#LeftSidebar { background-color: #131316; border-right: 1px solid rgba(255,255,255,0.06); }"
        )
        self._expanded: dict[str, bool] = {}
        self._show_all: dict[str, bool] = {}

        root = QVBoxLayout(self)
        root.setContentsMargins(0, 0, 0, 0)
        root.setSpacing(0)

        # Top Primary Actions
        top_box = QWidget()
        top_box.setStyleSheet("background: transparent;")
        tl = QVBoxLayout(top_box)
        tl.setContentsMargins(10, 10, 10, 4)
        tl.setSpacing(2)

        new_btn = GlassButton(
            "  New Conversation",
            idle_alpha=0.055,
            hover_alpha=0.12,
            border_alpha=0.09,
            radius=8,
            padding="7px 10px",
            text_color="#f4f4f5",
            font_size=12,
            font_weight=500,
            align_left=True,
        )
        new_btn.setIcon(svg_icon("plus", "#e4e4e7", 14))
        new_btn.setIconSize(icon_size(14))
        new_btn.clicked.connect(self.new_conversation_requested.emit)
        tl.addWidget(new_btn)

        auto_btn = self._nav_button("  Automations", "clock")
        auto_btn.clicked.connect(self.automations_requested.emit)
        tl.addWidget(auto_btn)

        cust_btn = self._nav_button("  Customizations", "briefcase")
        cust_btn.clicked.connect(self.customizations_requested.emit)
        tl.addWidget(cust_btn)
        root.addWidget(top_box)

        # Scrollable Projects + Pinned area
        scroll = QScrollArea()
        scroll.setWidgetResizable(True)
        scroll.setFrameShape(QFrame.Shape.NoFrame)
        scroll.setStyleSheet("background: transparent; border: none;")

        self._scroll_body = QWidget()
        self._scroll_body.setStyleSheet("background: transparent;")
        self._body_layout = QVBoxLayout(self._scroll_body)
        self._body_layout.setContentsMargins(8, 6, 8, 12)
        self._body_layout.setSpacing(3)
        self._body_layout.addStretch()

        scroll.setWidget(self._scroll_body)
        root.addWidget(scroll, 1)

        # Bottom Settings Footer
        footer = QFrame()
        footer.setStyleSheet("background: #131316; border-top: 1px solid rgba(255,255,255,0.06);")
        fl = QVBoxLayout(footer)
        fl.setContentsMargins(10, 6, 10, 6)
        settings_btn = self._nav_button("  Settings", "settings")
        settings_btn.clicked.connect(self.settings_requested.emit)
        fl.addWidget(settings_btn)
        root.addWidget(footer)

    def _nav_button(self, text: str, icon_name: str) -> QPushButton:
        btn = GlassButton(
            text,
            idle_alpha=0.0,
            hover_alpha=0.06,
            border_alpha=0.0,
            radius=7,
            padding="6px 8px",
            text_color="#a1a1aa",
            hover_text_color="#f4f4f5",
            font_size=12,
            font_weight=400,
            align_left=True,
        )
        btn.setIcon(svg_icon(icon_name, "#71717a", 14))
        btn.setIconSize(icon_size(14))
        return btn

    def refresh(
        self,
        accounts: list[AccountInfo],
        conversations: list[ConversationSummary],
        pinned_ids: list[str],
        active_conv_id: Optional[str] = None,
    ) -> None:
        while self._body_layout.count():
            item = self._body_layout.takeAt(0)
            if item.widget():
                item.widget().deleteLater()

        # Pinned Conversations
        pinned_convs = [c for c in conversations if c.conversation_id in pinned_ids]
        if pinned_convs:
            hdr = QLabel("Pinned Conversations")
            hdr.setStyleSheet("color: #71717a; font-size: 11px; font-weight: 500; padding: 6px 8px 2px 8px; background: transparent;")
            self._body_layout.addWidget(hdr)
            for conv in pinned_convs:
                self._body_layout.addWidget(self._make_conv_row(conv, active_conv_id, pinned=True))

        # Projects Header
        proj_hdr = QWidget()
        proj_hdr.setStyleSheet("background: transparent;")
        phl = QHBoxLayout(proj_hdr)
        phl.setContentsMargins(8, 10, 4, 2)
        phl.setSpacing(2)
        lbl = QLabel("Projects")
        lbl.setStyleSheet("color: #71717a; font-size: 11px; font-weight: 500; background: transparent;")
        phl.addWidget(lbl)
        phl.addStretch()

        filt_btn = QPushButton()
        filt_btn.setIcon(svg_icon("filter", "#71717a", 13))
        filt_btn.setIconSize(icon_size(13))
        filt_btn.setFixedSize(22, 22)
        filt_btn.setToolTip("Verlauf & Dashboard")
        filt_btn.setStyleSheet(
            "QPushButton { background: transparent; border: none; border-radius: 5px; }"
            "QPushButton:hover { background: rgba(255,255,255,0.06); }"
        )
        filt_btn.clicked.connect(self.filter_requested.emit)
        phl.addWidget(filt_btn)

        add_btn = QPushButton()
        add_btn.setIcon(svg_icon("folder-plus", "#71717a", 13))
        add_btn.setIconSize(icon_size(13))
        add_btn.setFixedSize(22, 22)
        add_btn.setToolTip("Neuen Account / Projekt anlegen")
        add_btn.setStyleSheet(
            "QPushButton { background: transparent; border: none; border-radius: 5px; }"
            "QPushButton:hover { background: rgba(255,255,255,0.06); }"
        )
        add_btn.clicked.connect(self.add_account_requested.emit)
        phl.addWidget(add_btn)
        self._body_layout.addWidget(proj_hdr)

        # Accounts / Projects Tree
        for acc in accounts:
            expanded = self._expanded.get(acc.id, True)
            acc_convs = [c for c in conversations if c.account_id == acc.id]

            row_w = QWidget()
            row_w.setStyleSheet("background: transparent;")
            rl = QHBoxLayout(row_w)
            rl.setContentsMargins(2, 0, 2, 0)
            rl.setSpacing(2)

            acc_btn = QPushButton(f"  {acc.name}")
            acc_btn.setIcon(svg_icon("folder-open" if expanded else "folder", "#71717a", 14))
            acc_btn.setIconSize(icon_size(14))
            acc_btn.setCursor(Qt.CursorShape.PointingHandCursor)
            acc_btn.setStyleSheet(
                "QPushButton { background: transparent; color: #d4d4d8; border: none; border-radius: 6px; padding: 5px 8px; text-align: left; font-size: 12.5px; font-weight: 500; }"
                "QPushButton:hover { background: rgba(255,255,255,0.05); color: #ffffff; }"
            )
            acc_btn.clicked.connect(lambda _=False, aid=acc.id: self._toggle_account(aid, accounts, conversations, pinned_ids, active_conv_id))
            acc_btn.setContextMenuPolicy(Qt.ContextMenuPolicy.CustomContextMenu)
            acc_btn.customContextMenuRequested.connect(
                lambda pos, a=acc, b=acc_btn: self._show_account_context(a, b.mapToGlobal(pos))
            )
            rl.addWidget(acc_btn, 1)

            quick_chat = QPushButton()
            quick_chat.setIcon(svg_icon("plus", "#71717a", 12))
            quick_chat.setIconSize(icon_size(12))
            quick_chat.setFixedSize(22, 22)
            quick_chat.setToolTip(f"Neuer Chat mit {acc.name}")
            quick_chat.setStyleSheet(
                "QPushButton { background: transparent; border: none; border-radius: 5px; }"
                "QPushButton:hover { background: rgba(255,255,255,0.08); }"
            )
            quick_chat.clicked.connect(lambda _=False, aid=acc.id: self.start_chat_for_account.emit(aid))
            rl.addWidget(quick_chat)
            self._body_layout.addWidget(row_w)

            if expanded and acc_convs:
                show_all = self._show_all.get(acc.id, False)
                visible = acc_convs if show_all else acc_convs[:5]
                for conv in visible:
                    self._body_layout.addWidget(
                        self._make_conv_row(conv, active_conv_id, pinned=(conv.conversation_id in pinned_ids), indent=16)
                    )
                if len(acc_convs) > 5:
                    more_btn = QPushButton("Show less" if show_all else f"See all ({len(acc_convs)})")
                    more_btn.setCursor(Qt.CursorShape.PointingHandCursor)
                    more_btn.setStyleSheet(
                        "QPushButton { background: transparent; color: #71717a; border: none; padding: 2px 0 4px 24px; text-align: left; font-size: 11px; }"
                        "QPushButton:hover { color: #d4d4d8; }"
                    )
                    more_btn.clicked.connect(
                        lambda _=False, aid=acc.id: self._toggle_show_all(aid, accounts, conversations, pinned_ids, active_conv_id)
                    )
                    self._body_layout.addWidget(more_btn)

        self._body_layout.addStretch()

    def _make_conv_row(
        self,
        conv: ConversationSummary,
        active_conv_id: Optional[str],
        pinned: bool = False,
        indent: int = 8,
    ) -> QWidget:
        w = QWidget()
        is_active = conv.conversation_id == active_conv_id
        w.setStyleSheet(
            f"QWidget {{ background: {'rgba(255,255,255,0.07)' if is_active else 'transparent'}; border-radius: 6px; }}"
            "QWidget:hover { background: rgba(255,255,255,0.05); }"
        )
        hl = QHBoxLayout(w)
        hl.setContentsMargins(indent, 3, 8, 3)
        hl.setSpacing(6)

        title = conv.title if len(conv.title) <= 23 else conv.title[:22] + "…"
        btn = QPushButton(title)
        btn.setCursor(Qt.CursorShape.PointingHandCursor)
        btn.setToolTip(conv.title)
        btn.setStyleSheet(
            f"QPushButton {{ background: transparent; color: {'#ffffff' if is_active else '#a1a1aa'}; border: none; text-align: left; font-size: 12px; padding: 2px 0; }}"
            "QPushButton:hover { color: #ffffff; }"
        )
        btn.clicked.connect(
            lambda _=False, aid=conv.account_id, cid=conv.conversation_id: self.open_conversation_requested.emit(aid, cid)
        )
        btn.setContextMenuPolicy(Qt.ContextMenuPolicy.CustomContextMenu)
        btn.customContextMenuRequested.connect(
            lambda pos, aid=conv.account_id, cid=conv.conversation_id, b=btn: self._show_conv_context(aid, cid, pinned, b.mapToGlobal(pos))
        )
        hl.addWidget(btn, 1)

        rel = format_rel_short(conv.updated_at)
        if rel:
            t_lbl = QLabel(rel)
            t_lbl.setStyleSheet("color: #71717a; font-size: 11px; background: transparent;")
            hl.addWidget(t_lbl)

        if is_active or pinned:
            dot = QFrame()
            dot.setFixedSize(6, 6)
            dot.setStyleSheet("background-color: #3b82f6; border-radius: 3px;")
            hl.addWidget(dot)

        del_b = GlassButton(idle_alpha=0.0, hover_alpha=0.14, border_alpha=0.0, radius=5, padding="0px")
        del_b.setIcon(svg_icon("trash", "#71717a", 11))
        del_b.setIconSize(icon_size(11))
        del_b.setFixedSize(18, 18)
        del_b.setToolTip("Konversation loeschen")
        del_b.clicked.connect(
            lambda _=False, aid=conv.account_id, cid=conv.conversation_id: self.delete_conversation_requested.emit(aid, cid)
        )
        hl.addWidget(del_b)

        return w

    def _toggle_account(self, aid, accounts, conversations, pinned_ids, active_conv_id) -> None:
        self._expanded[aid] = not self._expanded.get(aid, True)
        self.refresh(accounts, conversations, pinned_ids, active_conv_id)

    def _toggle_show_all(self, aid, accounts, conversations, pinned_ids, active_conv_id) -> None:
        self._show_all[aid] = not self._show_all.get(aid, False)
        self.refresh(accounts, conversations, pinned_ids, active_conv_id)

    def _show_account_context(self, acc: AccountInfo, global_pos) -> None:
        menu = GlassMenu(self)
        menu.addAction(svg_icon("plus", "#a1a1aa", 13), "New Chat", lambda: self.start_chat_for_account.emit(acc.id))
        menu.addAction(svg_icon("terminal", "#a1a1aa", 13), "Open Terminal (PTY)", lambda: self.start_terminal_for_account.emit(acc.id))
        if not acc.is_main:
            menu.addSeparator()
            menu.addAction("Rename...", lambda: self.rename_account_requested.emit(acc.id))
            menu.addAction("Logout", lambda: self.logout_account_requested.emit(acc.id))
            menu.addAction(svg_icon("trash", "#fca5a5", 13), "Delete", lambda: self.delete_account_requested.emit(acc.id))
        menu.exec(global_pos)

    def _show_conv_context(self, account_id: str, conv_id: str, pinned: bool, global_pos) -> None:
        menu = GlassMenu(self)
        menu.addAction("Unpin Conversation" if pinned else "Pin Conversation", lambda: self.toggle_pin_requested.emit(conv_id))
        menu.addSeparator()
        menu.addAction(svg_icon("trash", "#fca5a5", 13), "Delete Conversation", lambda: self.delete_conversation_requested.emit(account_id, conv_id))
        menu.exec(global_pos)
