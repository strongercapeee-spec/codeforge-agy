from __future__ import annotations

import time
import uuid
from typing import Optional

from PySide6.QtCore import QPoint, Qt
from PySide6.QtGui import QKeySequence, QMouseEvent, QShortcut
from PySide6.QtWidgets import (
    QFileDialog,
    QFrame,
    QHBoxLayout,
    QInputDialog,
    QMainWindow,
    QMenu,
    QMessageBox,
    QPushButton,
    QSplitter,
    QVBoxLayout,
    QWidget,
)

from ..core.backend import CodeForgeBackend, FALLBACK_MODELS
from ..core.models import (
    AccountInfo,
    AgyModelInfo,
    AppSettings,
    ChatToolStep,
    ChatTurn,
    ConversationDetail,
)
from ..core.runner import HeadlessTurnWorker, PtyTerminalWidget
from .chat_view import ChatPaneWidget
from .code_viewer import CodeViewerWidget
from .icons import icon_size, svg_icon
from .motion import GlassButton, GlassMenu, animate_drawer_width
from .right_panel import RightPanelWidget
from .settings_dialog import AntigravitySettingsDialog
from .sidebar import AntigravitySidebar
from .theme import AntigravityLogoWidget


class _TopDragBar(QFrame):
    def __init__(self, win: QMainWindow, parent: Optional[QWidget] = None) -> None:
        super().__init__(parent)
        self._win = win
        self._drag_pos: Optional[QPoint] = None

    def mousePressEvent(self, event: QMouseEvent) -> None:
        if event.button() == Qt.MouseButton.LeftButton:
            handle = self._win.windowHandle()
            if handle and handle.startSystemMove():
                return
            self._drag_pos = event.globalPosition().toPoint() - self._win.frameGeometry().topLeft()

    def mouseMoveEvent(self, event: QMouseEvent) -> None:
        if self._drag_pos is not None and (event.buttons() & Qt.MouseButton.LeftButton):
            self._win.move(event.globalPosition().toPoint() - self._drag_pos)

    def mouseReleaseEvent(self, event: QMouseEvent) -> None:
        self._drag_pos = None

    def mouseDoubleClickEvent(self, event: QMouseEvent) -> None:
        if self._win.isMaximized():
            self._win.showNormal()
        else:
            self._win.showMaximized()


class AntigravityMainWindow(QMainWindow):
    def __init__(self, backend: CodeForgeBackend) -> None:
        super().__init__()
        self.backend = backend
        self.settings: AppSettings = self.backend.load_settings()
        self.accounts: list[AccountInfo] = []
        self.models_by_account: dict[str, list[AgyModelInfo]] = {}
        self._panes: list[QWidget] = []
        self._active_pane_idx: int = 0
        self._workers: dict[str, HeadlessTurnWorker] = {}

        self.setWindowFlags(Qt.WindowType.FramelessWindowHint | Qt.WindowType.Window)
        self.setWindowTitle("Antigravity")
        self.resize(1380, 860)
        self.setMinimumSize(960, 620)

        central = QWidget()
        self.setCentralWidget(central)
        root = QVBoxLayout(central)
        root.setContentsMargins(0, 0, 0, 0)
        root.setSpacing(0)

        # Integrated Frameless Glass Top Chrome
        chrome = _TopDragBar(self)
        chrome.setStyleSheet(
            "background-color: rgba(20, 20, 23, 0.96); border-bottom: 1px solid rgba(255,255,255,0.06);"
        )
        cl = QVBoxLayout(chrome)
        cl.setContentsMargins(0, 0, 0, 0)
        cl.setSpacing(0)

        # Row 1: Menu items + Window Controls
        menu_row = QWidget()
        menu_row.setFixedHeight(28)
        menu_row.setStyleSheet("background: transparent; border: none;")
        ml = QHBoxLayout(menu_row)
        ml.setContentsMargins(10, 0, 8, 0)
        ml.setSpacing(2)

        for label, builder in [
            ("Antigravity", self._menu_antigravity),
            ("Workspace", self._menu_workspace),
            ("View", self._menu_view),
            ("Window", self._menu_window),
        ]:
            mb = GlassButton(
                label,
                idle_alpha=0.0,
                hover_alpha=0.08,
                border_alpha=0.0,
                radius=6,
                padding="3px 8px",
                text_color="#a1a1aa",
                hover_text_color="#f4f4f5",
                font_size=11,
                font_weight=400,
            )
            mb.clicked.connect(lambda _=False, b=mb, fn=builder: fn().exec(b.mapToGlobal(b.rect().bottomLeft())))
            ml.addWidget(mb)

        ml.addStretch()

        for iname, tip, slot, hover_bg in [
            ("minus", "Minimize", self.showMinimized, "rgba(255,255,255,0.08)"),
            ("square", "Maximize", self._toggle_maximize, "rgba(255,255,255,0.08)"),
            ("x", "Close", self.close, "rgba(239,68,68,0.28)"),
        ]:
            wb = QPushButton()
            wb.setIcon(svg_icon(iname, "#a1a1aa", 12))
            wb.setIconSize(icon_size(12))
            wb.setFixedSize(24, 22)
            wb.setToolTip(tip)
            wb.setCursor(Qt.CursorShape.PointingHandCursor)
            wb.setStyleSheet(
                f"QPushButton {{ background: transparent; border: none; border-radius: 6px; }}"
                f"QPushButton:hover {{ background: {hover_bg}; }}"
            )
            wb.clicked.connect(slot)
            ml.addWidget(wb)

        cl.addWidget(menu_row)

        # Row 2: Vector Toolbar
        toolbar = QWidget()
        toolbar.setFixedHeight(32)
        toolbar.setStyleSheet("background: transparent; border: none;")
        tl = QHBoxLayout(toolbar)
        tl.setContentsMargins(12, 0, 10, 2)
        tl.setSpacing(3)

        tl.addWidget(AntigravityLogoWidget(16))
        tl.addSpacing(6)

        for icon, tip, slot in [
            ("panel-left", "Toggle Sidebar (Ctrl+B)", self.toggle_sidebar),
            ("columns", "Open Terminal Grid", self.open_terminal_grid),
            ("arrow-left", "Previous Pane", self._prev_pane),
            ("arrow-right", "Next Pane", self._next_pane),
            ("search", "Search History (Ctrl+K)", lambda: self.open_right_tab("history")),
        ]:
            b = self._tb_btn(icon, tip)
            b.clicked.connect(slot)
            tl.addWidget(b)

        tl.addStretch()

        for icon, tip, slot in [
            ("bell", "Active Sessions", lambda: self.open_right_tab("sessions")),
            ("panel-right", "Toggle Right Panel", self.toggle_right_panel),
            ("more-vertical", "Settings (Ctrl+,)", self.open_settings),
        ]:
            b = self._tb_btn(icon, tip)
            b.clicked.connect(slot)
            tl.addWidget(b)

        cl.addWidget(toolbar)
        root.addWidget(chrome)

        # Main 3-Column Body
        body = QWidget()
        bl = QHBoxLayout(body)
        bl.setContentsMargins(0, 0, 0, 0)
        bl.setSpacing(0)

        self.sidebar = AntigravitySidebar()
        self.sidebar.new_conversation_requested.connect(lambda: self.new_chat_pane())
        self.sidebar.automations_requested.connect(lambda: self.open_right_tab("sessions"))
        self.sidebar.customizations_requested.connect(lambda: self.open_right_tab("dashboard"))
        self.sidebar.filter_requested.connect(lambda: self.open_right_tab("history"))
        self.sidebar.settings_requested.connect(self.open_settings)
        self.sidebar.add_account_requested.connect(self.add_account)
        self.sidebar.start_chat_for_account.connect(self.new_chat_pane)
        self.sidebar.start_terminal_for_account.connect(self.new_terminal_pane)
        self.sidebar.rename_account_requested.connect(self.rename_account)
        self.sidebar.logout_account_requested.connect(self.logout_account)
        self.sidebar.delete_account_requested.connect(self.delete_account)
        self.sidebar.open_conversation_requested.connect(self.open_conversation)
        self.sidebar.delete_conversation_requested.connect(self.delete_conversation)
        self.sidebar.toggle_pin_requested.connect(self.toggle_pin_conversation)
        bl.addWidget(self.sidebar)

        self._center_splitter = QSplitter(Qt.Orientation.Horizontal)
        self._center_splitter.setStyleSheet("QSplitter { background: #0b0b0d; } QSplitter::handle { background: rgba(255,255,255,0.06); width: 2px; }")
        bl.addWidget(self._center_splitter, 1)

        self.right_panel = RightPanelWidget()
        self.right_panel.setVisible(False)
        self.right_panel.close_requested.connect(lambda: self.right_panel.setVisible(False))
        self.right_panel.refresh_weekly_requested.connect(self.refresh_weekly_all)
        self.right_panel.new_chat_requested.connect(self.new_chat_pane)
        self.right_panel.new_terminal_requested.connect(self.new_terminal_pane)
        self.right_panel.open_conversation_requested.connect(self.open_conversation)
        self.right_panel.delete_conversation_requested.connect(self.delete_conversation)
        bl.addWidget(self.right_panel)

        root.addWidget(body, 1)

        self._setup_shortcuts()
        self.reload_state()
        self.new_chat_pane()

    def _tb_btn(self, icon_name: str, tip: str) -> QPushButton:
        b = GlassButton(
            idle_alpha=0.0,
            hover_alpha=0.085,
            border_alpha=0.0,
            radius=6,
            padding="0px",
        )
        b.setIcon(svg_icon(icon_name, "#a1a1aa", 14))
        b.setIconSize(icon_size(14))
        b.setFixedSize(26, 24)
        b.setToolTip(tip)
        return b

    def _toggle_maximize(self) -> None:
        if self.isMaximized():
            self.showNormal()
        else:
            self.showMaximized()

    def _menu_antigravity(self) -> QMenu:
        m = GlassMenu(self)
        m.addAction(svg_icon("settings", "#a1a1aa", 13), "Settings...", self.open_settings)
        m.addAction(svg_icon("refresh", "#a1a1aa", 13), "Refresh Weekly Limits", self.refresh_weekly_all)
        m.addSeparator()
        m.addAction("Quit", self.close)
        return m

    def _menu_workspace(self) -> QMenu:
        m = GlassMenu(self)
        m.addAction(svg_icon("plus", "#a1a1aa", 13), "New Conversation", lambda: self.new_chat_pane())
        m.addAction(svg_icon("terminal", "#a1a1aa", 13), "New Terminal (PTY)", lambda: self.new_terminal_pane())
        m.addAction(svg_icon("file-code", "#a1a1aa", 13), "Open File in Code Viewer...", self.open_code_file)
        m.addSeparator()
        m.addAction(svg_icon("folder-plus", "#a1a1aa", 13), "Add Account...", self.add_account)
        return m

    def _menu_view(self) -> QMenu:
        m = GlassMenu(self)
        m.addAction(svg_icon("panel-left", "#a1a1aa", 13), "Toggle Sidebar", self.toggle_sidebar)
        m.addAction(svg_icon("panel-right", "#a1a1aa", 13), "Toggle Right Panel", self.toggle_right_panel)
        m.addAction(svg_icon("search", "#a1a1aa", 13), "Conversation History", lambda: self.open_right_tab("history"))
        return m

    def _menu_window(self) -> QMenu:
        m = GlassMenu(self)
        m.addAction(svg_icon("columns", "#a1a1aa", 13), "Open Terminal Grid", self.open_terminal_grid)
        return m

    def open_code_file(self) -> None:
        path, _ = QFileDialog.getOpenFileName(self, "Open File", str(self.settings.resolved_cwd(self.backend.paths)))
        if not path:
            return
        pid = f"code-{uuid.uuid4()}"
        viewer = CodeViewerWidget(pid, path)
        viewer.closed.connect(self._close_terminal_pane)
        self._panes.append(viewer)
        self._center_splitter.addWidget(viewer)
        self._active_pane_idx = len(self._panes) - 1
        self.reload_state()

    def _setup_shortcuts(self) -> None:
        QShortcut(QKeySequence("Ctrl+N"), self, activated=lambda: self.new_chat_pane())
        QShortcut(QKeySequence("Ctrl+B"), self, activated=self.toggle_sidebar)
        QShortcut(QKeySequence("Ctrl+K"), self, activated=lambda: self.open_right_tab("history"))
        QShortcut(QKeySequence("Ctrl+,"), self, activated=self.open_settings)
        QShortcut(QKeySequence("Escape"), self, activated=self._abort_active)

    def reload_state(self) -> None:
        self.settings = self.backend.load_settings()
        self.accounts = self.backend.list_accounts()
        agy = self.backend.discover_agy(self.settings.agy_path)
        convs = self.backend.list_conversations()

        active_conv_id = None
        if 0 <= self._active_pane_idx < len(self._panes):
            p = self._panes[self._active_pane_idx]
            if isinstance(p, ChatPaneWidget):
                active_conv_id = p.conversation_id

        self.sidebar.refresh(self.accounts, convs, self.settings.pinned_conversations, active_conv_id)

        pane_labels = []
        for p in self._panes:
            if isinstance(p, ChatPaneWidget):
                pane_labels.append(f"Chat · {p.account_name} · {p.title}")
            elif isinstance(p, PtyTerminalWidget):
                pane_labels.append(f"Terminal · {p.account_name}")

        self.right_panel.refresh(self.accounts, agy, convs, pane_labels)

        for p in self._panes:
            if isinstance(p, ChatPaneWidget):
                models = self.models_by_account.get(p.account_id, FALLBACK_MODELS)
                p.sync_controls(self.accounts, models, self.settings.username, self.settings.send_key == "ctrl+enter")

    def _primary_account(self) -> AccountInfo:
        for a in self.accounts:
            if not a.is_main:
                return a
        return self.accounts[0]

    def new_chat_pane(self, account_id: Optional[str] = None, replace_single_empty: bool = True) -> None:
        if not self.accounts:
            self.accounts = self.backend.list_accounts()
        acc = next((a for a in self.accounts if a.id == account_id), None) or self._primary_account()
        cwd = str(self.settings.resolved_cwd(self.backend.paths))

        if replace_single_empty:
            for i, p in enumerate(self._panes):
                if isinstance(p, ChatPaneWidget) and not p.turns and not p.active_turn_id:
                    p.account_id = acc.id
                    p.account_name = acc.name
                    p.cwd = cwd
                    p.conversation_id = None
                    p.agy_conversation_id = None
                    p.title = "New Conversation"
                    self._active_pane_idx = i
                    self.reload_state()
                    return

        # Enforce max 2 side-by-side chat conversations
        chat_indices = [i for i, p in enumerate(self._panes) if isinstance(p, ChatPaneWidget)]
        if len(chat_indices) >= 2:
            target_idx = (
                self._active_pane_idx
                if self._active_pane_idx in chat_indices
                else chat_indices[-1]
            )
            target = self._panes[target_idx]
            if isinstance(target, ChatPaneWidget):
                if target.active_turn_id and target.active_turn_id in self._workers:
                    self._workers[target.active_turn_id].abort()
                target.account_id = acc.id
                target.account_name = acc.name
                target.cwd = cwd
                target.conversation_id = None
                target.agy_conversation_id = None
                target.title = "New Conversation"
                target.turns = []
                target.render_turns()
                self._active_pane_idx = target_idx
                self.reload_state()
                return

        pane_id = str(uuid.uuid4())
        pane = ChatPaneWidget(
            pane_id=pane_id,
            account_id=acc.id,
            account_name=acc.name,
            cwd=cwd,
            model=self.settings.default_model,
            effort=self.settings.default_effort,
            mode=self.settings.default_mode,
            username=self.settings.username,
        )
        pane.send_prompt.connect(self._on_send_prompt)
        pane.abort_turn.connect(self._on_abort_turn)
        pane.account_changed.connect(self._on_pane_account_changed)
        pane.cwd_changed.connect(self._on_pane_cwd_changed)
        pane.model_changed.connect(self._on_pane_model_changed)
        pane.effort_changed.connect(self._on_pane_effort_changed)
        pane.mode_changed.connect(self._on_pane_mode_changed)
        pane.open_terminal.connect(self._open_terminal_from_chat)
        pane.open_file.connect(self.open_code_file)
        pane.slash_action.connect(self._on_slash_action)
        pane.close_requested.connect(self._close_chat_pane)
        pane.delete_requested.connect(self._delete_chat_pane)
        pane.split_requested.connect(self._split_chat_pane)

        self._panes.append(pane)
        self._center_splitter.addWidget(pane)
        self._active_pane_idx = len(self._panes) - 1
        self.reload_state()

    def _close_chat_pane(self, pane_id: str) -> None:
        for i, p in enumerate(self._panes):
            if isinstance(p, ChatPaneWidget) and p.pane_id == pane_id:
                if p.active_turn_id and p.active_turn_id in self._workers:
                    self._workers[p.active_turn_id].abort()
                self._panes.pop(i)
                p.setParent(None)
                p.deleteLater()
                break
        if not self._panes:
            self.new_chat_pane(replace_single_empty=False)
        else:
            self._active_pane_idx = max(0, min(self._active_pane_idx, len(self._panes) - 1))
            self.reload_state()

    def _delete_chat_pane(self, pane_id: str) -> None:
        pane = self._find_chat_pane(pane_id)
        if not pane:
            return
        if pane.conversation_id:
            self.backend.delete_conversation(pane.account_id, pane.conversation_id)
        self._close_chat_pane(pane_id)

    def _split_chat_pane(self, pane_id: str) -> None:
        chat_count = sum(1 for p in self._panes if isinstance(p, ChatPaneWidget))
        if chat_count >= 2:
            return
        pane = self._find_chat_pane(pane_id)
        self.new_chat_pane(pane.account_id if pane else None, replace_single_empty=False)

    def new_terminal_pane(self, account_id: Optional[str] = None, cwd: Optional[str] = None) -> None:
        if not self.accounts:
            self.accounts = self.backend.list_accounts()
        acc = next((a for a in self.accounts if a.id == account_id), None) or self._primary_account()
        work_dir = cwd or str(self.settings.resolved_cwd(self.backend.paths))
        pane_id = f"term-{uuid.uuid4()}"
        term = PtyTerminalWidget(pane_id, self.backend, self.settings, acc.id, acc.name, work_dir)
        term.closed.connect(self._close_terminal_pane)
        self._panes.append(term)
        self._center_splitter.addWidget(term)
        self._active_pane_idx = len(self._panes) - 1
        self.reload_state()

    def _open_terminal_from_chat(self, pane_id: str) -> None:
        pane = self._find_chat_pane(pane_id)
        if pane:
            self.new_terminal_pane(pane.account_id, pane.cwd)

    def _close_terminal_pane(self, pane_id: str) -> None:
        for i, p in enumerate(self._panes):
            if isinstance(p, (PtyTerminalWidget, CodeViewerWidget)) and p.pane_id == pane_id:
                self._panes.pop(i)
                p.setParent(None)
                p.deleteLater()
                break
        if not self._panes:
            self.new_chat_pane()
        else:
            self._active_pane_idx = max(0, min(self._active_pane_idx, len(self._panes) - 1))
            self.reload_state()

    def open_terminal_grid(self) -> None:
        saved = [a for a in self.accounts if not a.is_main]
        targets = saved if saved else self.accounts[:1]
        for acc in targets:
            self.new_terminal_pane(acc.id)

    def open_conversation(self, account_id: str, conversation_id: str) -> None:
        for i, p in enumerate(self._panes):
            if isinstance(p, ChatPaneWidget) and p.conversation_id == conversation_id and p.account_id == account_id:
                self._active_pane_idx = i
                self.reload_state()
                return
        try:
            detail = self.backend.load_conversation(account_id, conversation_id)
        except Exception as exc:
            QMessageBox.warning(self, "Fehler", str(exc))
            return

        self.new_chat_pane(account_id, replace_single_empty=True)
        pane = self._panes[self._active_pane_idx]
        if isinstance(pane, ChatPaneWidget):
            pane.conversation_id = detail.conversation_id
            pane.title = detail.title
            pane.cwd = detail.cwd or pane.cwd
            pane.model = detail.model or pane.model
            pane.effort = detail.effort or pane.effort
            pane.mode = detail.mode or pane.mode
            pane.turns = detail.turns
            pane.render_turns()
            self.reload_state()

    def delete_conversation(self, account_id: str, conversation_id: str) -> None:
        self.backend.delete_conversation(account_id, conversation_id)
        for p in list(self._panes):
            if isinstance(p, ChatPaneWidget) and p.account_id == account_id and p.conversation_id == conversation_id:
                self._close_chat_pane(p.pane_id)
                return
        self.reload_state()

    def toggle_pin_conversation(self, conversation_id: str) -> None:
        if conversation_id in self.settings.pinned_conversations:
            self.settings.pinned_conversations.remove(conversation_id)
        else:
            self.settings.pinned_conversations.append(conversation_id)
        self.backend.save_settings(self.settings)
        self.reload_state()

    def _find_chat_pane(self, pane_id: str) -> Optional[ChatPaneWidget]:
        for p in self._panes:
            if isinstance(p, ChatPaneWidget) and p.pane_id == pane_id:
                return p
        return None

    def _on_send_prompt(self, pane_id: str, prompt: str) -> None:
        pane = self._find_chat_pane(pane_id)
        if not pane or pane.active_turn_id:
            return

        worker = HeadlessTurnWorker(
            backend=self.backend,
            settings=self.settings,
            pane_id=pane_id,
            account_id=pane.account_id,
            cwd=pane.cwd,
            prompt=prompt,
            model=pane.model,
            effort=pane.effort,
            mode=pane.mode,
            conversation_id=pane.agy_conversation_id,
        )
        turn = ChatTurn(
            id=worker.turn_id,
            prompt=prompt,
            model=pane.model,
            effort=pane.effort,
            mode=pane.mode,
            status="running",
            created_at=int(time.time() * 1000),
        )
        if not pane.turns:
            pane.title = prompt[:48]
        pane.turns.append(turn)
        pane.active_turn_id = worker.turn_id
        pane.start_live_timer()
        pane.render_turns()
        pane.sync_controls(
            self.accounts,
            self.models_by_account.get(pane.account_id, FALLBACK_MODELS),
            self.settings.username,
            self.settings.send_key == "ctrl+enter",
        )

        self._workers[worker.turn_id] = worker
        worker.event_received.connect(self._on_worker_event)
        worker.turn_finished.connect(self._on_worker_finished)
        worker.start()

    def _on_worker_event(self, pane_id: str, turn_id: str, ev: dict) -> None:
        pane = self._find_chat_pane(pane_id)
        if not pane:
            return
        ev_type = ev.get("type")
        if ev_type == "init" and ev.get("conversationId"):
            pane.agy_conversation_id = str(ev["conversationId"])
            return

        turn = next((t for t in pane.turns if t.id == turn_id), None)
        if not turn:
            return

        if ev_type == "text":
            turn.response += str(ev.get("text", ""))
        elif ev_type == "reasoning":
            turn.reasoning += str(ev.get("text", ""))
        elif ev_type == "tool_start" and isinstance(ev.get("tool"), ChatToolStep):
            turn.tools.append(ev["tool"])
        elif ev_type == "tool_done":
            tid = str(ev.get("id", ""))
            for t in turn.tools:
                if t.id == tid:
                    t.status = str(ev.get("status", "done"))
                    t.output = str(ev.get("output", ""))
        elif ev_type == "usage":
            turn.input_tokens = int(ev.get("inputTokens", turn.input_tokens))
            turn.output_tokens = int(ev.get("outputTokens", turn.output_tokens))
            turn.thinking_tokens = int(ev.get("thinkingTokens", turn.thinking_tokens))
        elif ev_type == "error":
            turn.error = str(ev.get("message", "Error"))

        pane.render_turns()

    def _on_worker_finished(self, pane_id: str, turn_id: str, finished_turn: ChatTurn) -> None:
        self._workers.pop(turn_id, None)
        pane = self._find_chat_pane(pane_id)
        if not pane:
            return
        pane.stop_live_timer()
        pane.active_turn_id = None
        for i, t in enumerate(pane.turns):
            if t.id == turn_id:
                pane.turns[i] = finished_turn
                break

        if not pane.conversation_id:
            pane.conversation_id = str(uuid.uuid4())
        self.backend.save_conversation(
            ConversationDetail(
                conversation_id=pane.agy_conversation_id,
                account_id=pane.account_id,
                account_name=pane.account_name,
                title=pane.title,
                cwd=pane.cwd,
                model=pane.model,
                effort=pane.effort,
                mode=pane.mode,
                updated_at=int(time.time() * 1000),
                turns=pane.turns,
            )
        )
        pane.render_turns()
        self.reload_state()

    def _on_abort_turn(self, pane_id: str) -> None:
        pane = self._find_chat_pane(pane_id)
        if pane and pane.active_turn_id and pane.active_turn_id in self._workers:
            self._workers[pane.active_turn_id].abort()

    def _abort_active(self) -> None:
        if 0 <= self._active_pane_idx < len(self._panes):
            p = self._panes[self._active_pane_idx]
            if isinstance(p, ChatPaneWidget) and p.active_turn_id:
                self._on_abort_turn(p.pane_id)

    def _on_pane_account_changed(self, pane_id: str, account_id: str) -> None:
        pane = self._find_chat_pane(pane_id)
        acc = next((a for a in self.accounts if a.id == account_id), None)
        if pane and acc:
            pane.account_id = acc.id
            pane.account_name = acc.name
            pane.conversation_id = None
            pane.agy_conversation_id = None
            self.reload_state()

    def _on_pane_cwd_changed(self, pane_id: str, cwd: str) -> None:
        pane = self._find_chat_pane(pane_id)
        if pane:
            pane.cwd = cwd

    def _on_pane_model_changed(self, pane_id: str, model: str) -> None:
        pane = self._find_chat_pane(pane_id)
        if pane:
            pane.model = model

    def _on_pane_effort_changed(self, pane_id: str, effort: str) -> None:
        pane = self._find_chat_pane(pane_id)
        if pane:
            pane.effort = effort

    def _on_pane_mode_changed(self, pane_id: str, mode: str) -> None:
        pane = self._find_chat_pane(pane_id)
        if pane:
            pane.mode = mode

    def _on_slash_action(self, pane_id: str, cmd: str) -> None:
        if cmd == "/new":
            self.new_chat_pane()
        elif cmd == "/terminal":
            self._open_terminal_from_chat(pane_id)
        elif cmd == "/settings":
            self.open_settings()
        elif cmd == "/usage":
            self.refresh_weekly_all()
        elif cmd == "/grid":
            self.open_terminal_grid()
        elif cmd == "/clear":
            pane = self._find_chat_pane(pane_id)
            if pane:
                pane.turns = []
                pane.conversation_id = None
                pane.render_turns()

    def toggle_sidebar(self) -> None:
        show = not self.sidebar.isVisible()
        animate_drawer_width(self.sidebar, show, 246)

    def toggle_right_panel(self) -> None:
        show = not self.right_panel.isVisible()
        animate_drawer_width(self.right_panel, show, 360)

    def open_right_tab(self, tab: str) -> None:
        if not self.right_panel.isVisible():
            animate_drawer_width(self.right_panel, True, 360)
        self.right_panel.set_tab(tab)

    def _prev_pane(self) -> None:
        if self._panes:
            self._active_pane_idx = max(0, self._active_pane_idx - 1)
            self.reload_state()

    def _next_pane(self) -> None:
        if self._panes:
            self._active_pane_idx = min(len(self._panes) - 1, self._active_pane_idx + 1)
            self.reload_state()

    def open_settings(self) -> None:
        agy = self.backend.discover_agy(self.settings.agy_path)
        models = self.models_by_account.get(self._primary_account().id, FALLBACK_MODELS)
        dlg = AntigravitySettingsDialog(self.settings, agy, self.accounts, models, self.backend.paths, self)
        dlg.refresh_weekly_requested.connect(self.refresh_weekly_all)
        dlg.settings_saved.connect(self._save_settings)
        dlg.exec()

    def _save_settings(self, next_settings: AppSettings) -> None:
        self.settings = self.backend.save_settings(next_settings)
        self.reload_state()

    def refresh_weekly_all(self) -> None:
        for acc in self.accounts:
            self.backend.refresh_weekly_for(acc.id, self.settings)
        self.reload_state()

    def add_account(self) -> None:
        name, ok = QInputDialog.getText(self, "New Account", "Account / Project name:")
        if ok and name.strip():
            try:
                created = self.backend.create_account(name.strip())
                self.reload_state()
                self.new_terminal_pane(created.id)
            except Exception as exc:
                QMessageBox.warning(self, "Fehler", str(exc))

    def rename_account(self, account_id: str) -> None:
        acc = next((a for a in self.accounts if a.id == account_id), None)
        if not acc:
            return
        name, ok = QInputDialog.getText(self, "Rename Account", "New name:", text=acc.name)
        if ok and name.strip():
            try:
                self.backend.rename_account(account_id, name.strip())
                self.reload_state()
            except Exception as exc:
                QMessageBox.warning(self, "Fehler", str(exc))

    def logout_account(self, account_id: str) -> None:
        if QMessageBox.question(self, "Logout", "Remove stored OAuth token for this account?") == QMessageBox.StandardButton.Yes:
            self.backend.logout_account(account_id)
            self.reload_state()

    def delete_account(self, account_id: str) -> None:
        if QMessageBox.question(self, "Delete Account", "Permanently delete this account profile?") == QMessageBox.StandardButton.Yes:
            self.backend.delete_account(account_id)
            self.reload_state()
