from __future__ import annotations

from dataclasses import replace
from typing import Optional

from PySide6.QtCore import Qt, Signal
from PySide6.QtWidgets import (
    QComboBox,
    QDialog,
    QFileDialog,
    QFrame,
    QHBoxLayout,
    QLabel,
    QLineEdit,
    QProgressBar,
    QPushButton,
    QScrollArea,
    QSlider,
    QStackedWidget,
    QVBoxLayout,
    QWidget,
)

from ..core.models import AccountInfo, AgyDiscovery, AgyModelInfo, AppSettings, CodeForgePaths
from .motion import smooth_fade_in


class AntigravitySettingsDialog(QDialog):
    settings_saved = Signal(object)  # AppSettings
    refresh_weekly_requested = Signal()

    def __init__(
        self,
        settings: AppSettings,
        agy: AgyDiscovery,
        accounts: list[AccountInfo],
        models: list[AgyModelInfo],
        paths: CodeForgePaths,
        parent: Optional[QWidget] = None,
    ) -> None:
        super().__init__(parent)
        self.setWindowTitle("Settings")
        self.resize(920, 680)
        self.setMinimumSize(780, 560)
        self._form = replace(settings)
        self._agy = agy
        self._accounts = accounts
        self._models = models
        self._paths = paths

        self.setStyleSheet("QDialog { background-color: #111113; }")

        root = QHBoxLayout(self)
        root.setContentsMargins(0, 0, 0, 0)
        root.setSpacing(0)

        # Left Settings Sidebar (#161618)
        sidebar = QFrame()
        sidebar.setFixedWidth(220)
        sidebar.setStyleSheet("QFrame { background-color: #161618; border-right: 1px solid rgba(255,255,255,0.06); }")
        sl = QVBoxLayout(sidebar)
        sl.setContentsMargins(10, 14, 10, 12)
        sl.setSpacing(2)

        hdr = QLabel("Settings")
        hdr.setStyleSheet("color: #71717a; font-size: 11px; font-weight: 500; padding: 2px 8px 6px 8px; border: none;")
        sl.addWidget(hdr)

        self._nav_btns: dict[str, QPushButton] = {}
        nav_items = [
            ("general", "General"),
            ("application", "Application"),
            ("shortcuts", "Shortcuts"),
            ("models", "Models"),
            ("accounts", "Accounts"),
        ]
        for nid, label in nav_items:
            btn = QPushButton(label)
            btn.setCursor(Qt.CursorShape.PointingHandCursor)
            btn.clicked.connect(lambda _=False, k=nid: self._select_section(k))
            self._nav_btns[nid] = btn
            sl.addWidget(btn)

        proj_hdr = QLabel("Projects")
        proj_hdr.setStyleSheet("color: #71717a; font-size: 11px; font-weight: 500; padding: 14px 8px 4px 8px; border: none;")
        sl.addWidget(proj_hdr)

        for acc in accounts:
            ab = QPushButton(acc.name)
            ab.setCursor(Qt.CursorShape.PointingHandCursor)
            ab.setStyleSheet(
                "QPushButton { background: transparent; color: #a1a1aa; border: none; border-radius: 6px; padding: 5px 10px; text-align: left; font-size: 12.5px; }"
                "QPushButton:hover { background: rgba(255,255,255,0.05); color: #f4f4f5; }"
            )
            ab.clicked.connect(lambda _=False: self._select_section("accounts"))
            sl.addWidget(ab)

        sl.addStretch()

        # Bottom User Profile Card
        prof = QFrame()
        prof.setStyleSheet("QFrame { background: transparent; border-top: 1px solid rgba(255,255,255,0.06); padding-top: 8px; }")
        pl = QHBoxLayout(prof)
        pl.setContentsMargins(4, 8, 4, 2)
        pl.setSpacing(10)

        disp_name = self._form.username.strip() or (accounts[0].name if accounts else "User")
        email = next((a.email for a in accounts if a.email), f"{len(accounts)} account(s)")

        avatar = QLabel(disp_name[:1].upper())
        avatar.setFixedSize(28, 28)
        avatar.setAlignment(Qt.AlignmentFlag.AlignCenter)
        avatar.setStyleSheet(
            "background-color: #d9481f; color: #ffffff; border-radius: 14px; font-size: 12px; font-weight: 600; border: none;"
        )
        pl.addWidget(avatar)

        meta_vl = QVBoxLayout()
        meta_vl.setSpacing(0)
        n_lbl = QLabel(disp_name)
        n_lbl.setStyleSheet("color: #f4f4f5; font-size: 12.5px; font-weight: 500; border: none;")
        e_lbl = QLabel(email)
        e_lbl.setStyleSheet("color: #71717a; font-size: 11px; border: none;")
        meta_vl.addWidget(n_lbl)
        meta_vl.addWidget(e_lbl)
        pl.addLayout(meta_vl, 1)
        sl.addWidget(prof)
        root.addWidget(sidebar)

        # Right Content Area
        right = QWidget()
        right.setStyleSheet("background-color: #111113;")
        rl = QVBoxLayout(right)
        rl.setContentsMargins(0, 0, 0, 0)
        rl.setSpacing(0)

        self._stack = QStackedWidget()
        rl.addWidget(self._stack, 1)

        self._stack.addWidget(self._build_general_page())
        self._stack.addWidget(self._build_application_page())
        self._stack.addWidget(self._build_shortcuts_page())
        self._stack.addWidget(self._build_models_page())
        self._stack.addWidget(self._build_accounts_page())

        # Footer Save/Cancel
        footer = QFrame()
        footer.setStyleSheet("QFrame { background: #141416; border-top: 1px solid rgba(255,255,255,0.06); }")
        fl = QHBoxLayout(footer)
        fl.setContentsMargins(32, 10, 32, 10)
        fl.addStretch()

        cancel_btn = QPushButton("Cancel")
        cancel_btn.setCursor(Qt.CursorShape.PointingHandCursor)
        cancel_btn.setStyleSheet(
            "QPushButton { background: transparent; color: #d4d4d8; border: 1px solid rgba(255,255,255,0.1); border-radius: 7px; padding: 6px 16px; font-size: 12px; }"
            "QPushButton:hover { background: rgba(255,255,255,0.06); }"
        )
        cancel_btn.clicked.connect(self.reject)
        fl.addWidget(cancel_btn)

        save_btn = QPushButton("Save")
        save_btn.setCursor(Qt.CursorShape.PointingHandCursor)
        save_btn.setStyleSheet(
            "QPushButton { background: #3b82f6; color: #ffffff; border: none; border-radius: 7px; padding: 6px 18px; font-size: 12px; font-weight: 600; }"
            "QPushButton:hover { background: #2563eb; }"
        )
        save_btn.clicked.connect(self._save)
        fl.addWidget(save_btn)
        rl.addWidget(footer)

        root.addWidget(right, 1)
        self._select_section("general")

    def showEvent(self, event) -> None:  # noqa: N802
        super().showEvent(event)
        smooth_fade_in(self, duration=160)

    def _select_section(self, key: str) -> None:
        idx = {"general": 0, "application": 1, "shortcuts": 2, "models": 3, "accounts": 4}.get(key, 0)
        self._stack.setCurrentIndex(idx)
        for nid, btn in self._nav_btns.items():
            active = nid == key
            btn.setStyleSheet(
                f"QPushButton {{ background: {'rgba(255,255,255,0.08)' if active else 'transparent'}; "
                f"color: {'#ffffff' if active else '#a1a1aa'}; border: none; border-radius: 7px; padding: 6px 10px; "
                f"text-align: left; font-size: 13px; font-weight: {'500' if active else '400'}; }}"
                "QPushButton:hover { background: rgba(255,255,255,0.05); color: #ffffff; }"
            )

    def _scroll_wrap(self, inner: QWidget) -> QScrollArea:
        sa = QScrollArea()
        sa.setWidgetResizable(True)
        sa.setFrameShape(QFrame.Shape.NoFrame)
        sa.setStyleSheet("background: #111113; border: none;")
        sa.setWidget(inner)
        return sa

    def _card_group(self) -> tuple[QFrame, QVBoxLayout]:
        card = QFrame()
        card.setStyleSheet(
            "QFrame { background-color: #161618; border: 1px solid rgba(255,255,255,0.07); border-radius: 12px; }"
        )
        vl = QVBoxLayout(card)
        vl.setContentsMargins(0, 0, 0, 0)
        vl.setSpacing(0)
        return card, vl

    def _row_widget(self, title: str, desc: str, right_widget: QWidget, divider: bool = True) -> QFrame:
        row = QFrame()
        border = "border-bottom: 1px solid rgba(255,255,255,0.06);" if divider else "border: none;"
        row.setStyleSheet(f"QFrame {{ background: transparent; border: none; {border} }}")
        hl = QHBoxLayout(row)
        hl.setContentsMargins(16, 12, 16, 12)
        hl.setSpacing(16)

        left = QVBoxLayout()
        left.setSpacing(2)
        t_lbl = QLabel(title)
        t_lbl.setStyleSheet("color: #f4f4f5; font-size: 13px; font-weight: 500; border: none;")
        d_lbl = QLabel(desc)
        d_lbl.setWordWrap(True)
        d_lbl.setStyleSheet("color: #71717a; font-size: 11.5px; border: none;")
        left.addWidget(t_lbl)
        left.addWidget(d_lbl)
        hl.addLayout(left, 1)
        hl.addWidget(right_widget)
        return row

    def _segmented(self, options: list[tuple[str, str]], current: str, on_change) -> QFrame:
        box = QFrame()
        box.setStyleSheet(
            "QFrame { background: #111113; border: 1px solid rgba(255,255,255,0.07); border-radius: 15px; }"
        )
        hl = QHBoxLayout(box)
        hl.setContentsMargins(3, 3, 3, 3)
        hl.setSpacing(2)
        btns: dict[str, QPushButton] = {}

        def update_styles(active_val: str) -> None:
            for val, b in btns.items():
                sel = val == active_val
                b.setStyleSheet(
                    f"QPushButton {{ background: {'#2a2a2f' if sel else 'transparent'}; "
                    f"color: {'#ffffff' if sel else '#a1a1aa'}; border: none; border-radius: 12px; padding: 4px 12px; font-size: 12px; }}"
                    "QPushButton:hover { color: #ffffff; }"
                )

        for val, label in options:
            b = QPushButton(label)
            b.setCursor(Qt.CursorShape.PointingHandCursor)
            b.clicked.connect(lambda _=False, v=val: (update_styles(v), on_change(v)))
            btns[val] = b
            hl.addWidget(b)

        update_styles(current)
        return box

    def _pill_combo(self, items: list[tuple[str, str]], current: str, on_change) -> QComboBox:
        cb = QComboBox()
        cb.setStyleSheet(
            "QComboBox { background: #232327; color: #e4e4e7; border: 1px solid rgba(255,255,255,0.08); border-radius: 14px; padding: 5px 14px; font-size: 12px; }"
        )
        for val, label in items:
            cb.addItem(label, val)
        idx = cb.findData(current)
        if idx >= 0:
            cb.setCurrentIndex(idx)
        cb.currentIndexChanged.connect(lambda _: on_change(str(cb.currentData())))
        return cb

    def _pill_button(self, text: str, on_click) -> QPushButton:
        b = QPushButton(text)
        b.setCursor(Qt.CursorShape.PointingHandCursor)
        b.setStyleSheet(
            "QPushButton { background: #232327; color: #e4e4e7; border: 1px solid rgba(255,255,255,0.08); border-radius: 14px; padding: 5px 14px; font-size: 12px; }"
            "QPushButton:hover { background: #2c2c31; }"
        )
        b.clicked.connect(on_click)
        return b

    def _build_general_page(self) -> QScrollArea:
        page = QWidget()
        vl = QVBoxLayout(page)
        vl.setContentsMargins(36, 28, 36, 28)
        vl.setSpacing(20)

        title = QLabel("General")
        title.setStyleSheet("color: #ffffff; font-size: 18px; font-weight: 600;")
        sub = QLabel("Configure agent execution, queued message delivery, and permissions.")
        sub.setStyleSheet("color: #71717a; font-size: 12px;")
        vl.addWidget(title)
        vl.addWidget(sub)

        # Interface Layout
        il_lbl = QLabel("Interface Layout")
        il_lbl.setStyleSheet("color: #e4e4e7; font-size: 12.5px; font-weight: 600; margin-top: 4px;")
        vl.addWidget(il_lbl)

        cards_row = QHBoxLayout()
        cards_row.setSpacing(12)
        self._layout_cards: dict[str, QPushButton] = {}
        for lid, ltitle, ldesc in [
            ("knowledge", "💼  Knowledge Work", "Simplified interface for research, writing, and everyday tasks."),
            ("engineering", "🛠  Software Engineering", "Full interface for coding, developer tools, and managing agents."),
        ]:
            c = QPushButton(f"{ltitle}\n\n{ldesc}")
            c.setCursor(Qt.CursorShape.PointingHandCursor)
            c.clicked.connect(lambda _=False, k=lid: self._set_layout_choice(k))
            self._layout_cards[lid] = c
            cards_row.addWidget(c, 1)
        self._set_layout_choice(self._form.interface_layout)
        vl.addLayout(cards_row)

        # Global Permissions
        gp_lbl = QLabel("Global Permissions")
        gp_lbl.setStyleSheet("color: #e4e4e7; font-size: 12.5px; font-weight: 600; margin-top: 6px;")
        vl.addWidget(gp_lbl)

        gp_card, gp_vl = self._card_group()
        gp_vl.addWidget(
            self._row_widget(
                "Permission preset",
                "Controls the actions the agent can take.",
                self._pill_combo(
                    [("accept-edits", "Default"), ("auto", "Auto"), ("plan", "Plan"), ("bypass", "Bypass")],
                    self._form.default_mode,
                    lambda v: setattr(self._form, "default_mode", v),
                ),
            )
        )
        gp_vl.addWidget(
            self._row_widget(
                "Terminal permission bypass",
                "Start interactive terminals with --dangerously-skip-permissions.",
                self._segmented(
                    [("off", "Off"), ("on", "On")],
                    "on" if self._form.dangerous_skip_permissions else "off",
                    lambda v: setattr(self._form, "dangerous_skip_permissions", v == "on"),
                ),
            )
        )
        self._cwd_desc_lbl = QLabel(self._form.default_cwd or str(self._paths.real_home))
        gp_vl.addWidget(
            self._row_widget(
                "Default working directory",
                self._form.default_cwd or str(self._paths.real_home),
                self._pill_button("Open", self._pick_cwd),
                divider=False,
            )
        )
        vl.addWidget(gp_card)

        # Input Box
        ib_lbl = QLabel("Input Box")
        ib_lbl.setStyleSheet("color: #e4e4e7; font-size: 12.5px; font-weight: 600; margin-top: 6px;")
        vl.addWidget(ib_lbl)

        ib_card, ib_vl = self._card_group()
        ib_vl.addWidget(
            self._row_widget(
                "Queued messages",
                "Configure when follow-up messages are sent.",
                self._segmented(
                    [("queue", "Queue"), ("immediate", "Send Immediately")],
                    self._form.queued_messages,
                    lambda v: setattr(self._form, "queued_messages", v),
                ),
            )
        )
        ib_vl.addWidget(
            self._row_widget(
                "Send message",
                "Choose which key sends a message in the chat composer.",
                self._segmented(
                    [("enter", "Enter"), ("ctrl+enter", "Ctrl+Enter")],
                    self._form.send_key,
                    lambda v: setattr(self._form, "send_key", v),
                ),
                divider=False,
            )
        )
        vl.addWidget(ib_card)

        # Voice Mode & Profile
        vm_lbl = QLabel("Voice mode & Profile")
        vm_lbl.setStyleSheet("color: #e4e4e7; font-size: 12.5px; font-weight: 600; margin-top: 6px;")
        vl.addWidget(vm_lbl)

        vm_card, vm_vl = self._card_group()
        vol_wrap = QWidget()
        vol_wrap.setStyleSheet("background: transparent; border: none;")
        vhl = QHBoxLayout(vol_wrap)
        vhl.setContentsMargins(0, 0, 0, 0)
        slider = QSlider(Qt.Orientation.Horizontal)
        slider.setRange(0, 100)
        slider.setFixedWidth(120)
        slider.setValue(self._form.voice_volume)
        vol_pct = QLabel(f"{self._form.voice_volume}%")
        vol_pct.setStyleSheet("color: #e4e4e7; font-size: 12px; border: none;")
        slider.valueChanged.connect(lambda v: (setattr(self._form, "voice_volume", v), vol_pct.setText(f"{v}%")))
        vhl.addWidget(slider)
        vhl.addWidget(vol_pct)
        vm_vl.addWidget(self._row_widget("Volume", "How loud Antigravity's voice is.", vol_wrap))

        name_edit = QLineEdit(self._form.username)
        name_edit.setFixedWidth(180)
        name_edit.setStyleSheet(
            "QLineEdit { background: #111113; color: #f4f4f5; border: 1px solid rgba(255,255,255,0.1); border-radius: 7px; padding: 5px 10px; font-size: 12px; }"
            "QLineEdit:focus { border-color: #3b82f6; }"
        )
        name_edit.textChanged.connect(lambda txt: setattr(self._form, "username", txt))
        vm_vl.addWidget(self._row_widget("Display name", "Shown in the welcome greeting.", name_edit))

        agy_status = f"{self._agy.path} ({self._agy.source})" if self._agy.found else "Not found"
        vm_vl.addWidget(
            self._row_widget(
                "agy CLI binary",
                self._form.agy_path or agy_status,
                self._pill_button("Open", self._pick_agy),
                divider=False,
            )
        )
        vl.addWidget(vm_card)
        vl.addStretch()
        return self._scroll_wrap(page)

    def _set_layout_choice(self, choice: str) -> None:
        self._form.interface_layout = choice
        for lid, btn in self._layout_cards.items():
            sel = lid == choice
            btn.setStyleSheet(
                f"QPushButton {{ background: {'rgba(59,130,246,0.12)' if sel else '#161618'}; "
                f"color: #e4e4e7; border: 1px solid {'rgba(59,130,246,0.5)' if sel else 'rgba(255,255,255,0.07)'}; "
                f"border-radius: 12px; padding: 14px; text-align: left; font-size: 12px; }}"
            )

    def _build_application_page(self) -> QScrollArea:
        page = QWidget()
        vl = QVBoxLayout(page)
        vl.setContentsMargins(36, 28, 36, 28)
        vl.setSpacing(16)
        t = QLabel("Application")
        t.setStyleSheet("color: #ffffff; font-size: 18px; font-weight: 600;")
        vl.addWidget(t)

        card, cvl = self._card_group()
        cvl.addWidget(self._row_widget("Platform", self._agy.platform, QLabel(self._agy.source)))
        cvl.addWidget(self._row_widget("Accounts directory", str(self._paths.accounts_root), QLabel("")))
        cvl.addWidget(self._row_widget("Weekly cache", str(self._paths.weekly_cache_dir), QLabel(""), divider=False))
        vl.addWidget(card)
        vl.addStretch()
        return self._scroll_wrap(page)

    def _build_shortcuts_page(self) -> QScrollArea:
        page = QWidget()
        vl = QVBoxLayout(page)
        vl.setContentsMargins(36, 28, 36, 28)
        vl.setSpacing(16)
        t = QLabel("Shortcuts")
        t.setStyleSheet("color: #ffffff; font-size: 18px; font-weight: 600;")
        vl.addWidget(t)

        card, cvl = self._card_group()
        shortcuts = [
            ("New Conversation", "Start a fresh Antigravity chat", "Ctrl + N"),
            ("Toggle Sidebar", "Show or hide the left Projects sidebar", "Ctrl + B"),
            ("Search History", "Open conversation search", "Ctrl + K"),
            ("Cycle Permission Mode", "Switch between Default / Auto / Plan / Bypass", "Shift + Tab"),
            ("Open Settings", "Open this Settings window", "Ctrl + ,"),
            ("Abort Turn", "Interrupt the running agent", "Esc"),
        ]
        for i, (name, desc, keys) in enumerate(shortcuts):
            k_lbl = QLabel(keys)
            k_lbl.setStyleSheet(
                "background: #232327; color: #e4e4e7; border: 1px solid rgba(255,255,255,0.08); border-radius: 6px; padding: 3px 8px; font-family: monospace; font-size: 11px;"
            )
            cvl.addWidget(self._row_widget(name, desc, k_lbl, divider=(i < len(shortcuts) - 1)))
        vl.addWidget(card)
        vl.addStretch()
        return self._scroll_wrap(page)

    def _build_models_page(self) -> QScrollArea:
        page = QWidget()
        vl = QVBoxLayout(page)
        vl.setContentsMargins(36, 28, 36, 28)
        vl.setSpacing(16)
        t = QLabel("Models")
        t.setStyleSheet("color: #ffffff; font-size: 18px; font-weight: 600;")
        vl.addWidget(t)

        card, cvl = self._card_group()
        cvl.addWidget(
            self._row_widget(
                "Default Model",
                "Model used when opening a new conversation.",
                self._pill_combo(
                    [(m.id, m.label) for m in self._models],
                    self._form.default_model,
                    lambda v: setattr(self._form, "default_model", v),
                ),
            )
        )
        cvl.addWidget(
            self._row_widget(
                "Reasoning Effort",
                "Thinking budget passed via --effort.",
                self._pill_combo(
                    [("low", "Low"), ("medium", "Medium"), ("high", "High"), ("xhigh", "XHigh"), ("max", "Max")],
                    self._form.default_effort,
                    lambda v: setattr(self._form, "default_effort", v),
                ),
                divider=False,
            )
        )
        vl.addWidget(card)
        vl.addStretch()
        return self._scroll_wrap(page)

    def _build_accounts_page(self) -> QScrollArea:
        page = QWidget()
        vl = QVBoxLayout(page)
        vl.setContentsMargins(36, 28, 36, 28)
        vl.setSpacing(16)

        top = QHBoxLayout()
        t = QLabel("Accounts & Weekly Quotas")
        t.setStyleSheet("color: #ffffff; font-size: 18px; font-weight: 600;")
        top.addWidget(t)
        top.addStretch()
        top.addWidget(self._pill_button("Refresh", self.refresh_weekly_requested.emit))
        vl.addLayout(top)

        card, cvl = self._card_group()
        for i, acc in enumerate(self._accounts):
            badge = QLabel("Connected" if acc.logged_in else "Offline")
            badge.setStyleSheet(
                f"background: {'rgba(16,185,129,0.15)' if acc.logged_in else 'rgba(113,113,122,0.2)'}; "
                f"color: {'#34d399' if acc.logged_in else '#a1a1aa'}; border-radius: 10px; padding: 3px 10px; font-size: 11px; border: none;"
            )
            cvl.addWidget(
                self._row_widget(
                    acc.name,
                    acc.email or ("Main profile" if acc.is_main else "Not logged in"),
                    badge,
                    divider=(i < len(self._accounts) - 1),
                )
            )
            for item in acc.weekly.items:
                bar = QProgressBar()
                bar.setRange(0, 100)
                bar.setValue(item.percent)
                bar.setTextVisible(False)
                bar.setFixedSize(140, 6)
                bar.setStyleSheet(
                    "QProgressBar { background: rgba(255,255,255,0.08); border-radius: 3px; border: none; }"
                    "QProgressBar::chunk { background: #3b82f6; border-radius: 3px; }"
                )
                cvl.addWidget(self._row_widget(f"  {item.group}", f"{item.percent}% remaining", bar, divider=False))
        vl.addWidget(card)
        vl.addStretch()
        return self._scroll_wrap(page)

    def _pick_cwd(self) -> None:
        chosen = QFileDialog.getExistingDirectory(self, "Default Working Directory", self._form.default_cwd)
        if chosen:
            self._form.default_cwd = chosen

    def _pick_agy(self) -> None:
        chosen, _ = QFileDialog.getOpenFileName(self, "Select agy binary", self._form.agy_path)
        if chosen:
            self._form.agy_path = chosen

    def _save(self) -> None:
        self.settings_saved.emit(self._form)
        self.accept()
