from __future__ import annotations

from dataclasses import dataclass, field
from pathlib import Path
from typing import Optional
import os


WEEKLY_COOLDOWN_SECS = 3600


@dataclass
class CodeForgePaths:
    real_home: Path
    codeforge_home: Path
    accounts_root: Path
    weekly_cache_dir: Path
    settings_file: Path

    @classmethod
    def detect(cls) -> "CodeForgePaths":
        real_home_env = os.environ.get("CODEFORGE_REAL_HOME", "").strip()
        real_home = Path(real_home_env) if real_home_env else Path.home()

        cf_home_env = os.environ.get("CODEFORGE_HOME", "").strip()
        codeforge_home = Path(cf_home_env) if cf_home_env else real_home / ".codeforge"

        return cls(
            real_home=real_home,
            codeforge_home=codeforge_home,
            accounts_root=codeforge_home / "agy-accounts",
            weekly_cache_dir=codeforge_home / "weekly-limits",
            settings_file=codeforge_home / "gui-settings.json",
        )

    def ensure_dirs(self) -> None:
        self.codeforge_home.mkdir(parents=True, exist_ok=True)
        self.accounts_root.mkdir(parents=True, exist_ok=True)
        self.weekly_cache_dir.mkdir(parents=True, exist_ok=True)

    def home_for(self, account_id: str) -> Path:
        return self.real_home if account_id == "-" else self.accounts_root / account_id

    def weekly_cache_file(self, account_id: str) -> Path:
        name = "_main" if account_id == "-" else account_id
        return self.weekly_cache_dir / name

    def chat_history_dir(self, account_id: str) -> Path:
        name = "_main" if account_id == "-" else account_id
        return self.codeforge_home / "chat-history" / name


@dataclass
class AppSettings:
    agy_path: str = ""
    default_cwd: str = ""
    dangerous_skip_permissions: bool = False
    extra_args: str = ""
    windows_shell: str = "powershell"
    username: str = "Paul"
    default_model: str = "gemini-4-hydrogen-medium"
    default_effort: str = "medium"
    default_mode: str = "accept-edits"
    interface_layout: str = "engineering"
    queued_messages: str = "queue"
    send_key: str = "enter"
    voice_volume: int = 100
    pinned_conversations: list[str] = field(default_factory=list)

    def resolved_cwd(self, paths: CodeForgePaths) -> Path:
        if self.default_cwd.strip():
            p = Path(self.default_cwd.strip())
            if p.is_dir():
                return p
        return paths.real_home


@dataclass
class AgyDiscovery:
    found: bool
    path: Optional[str]
    source: str
    platform: str


@dataclass
class WeeklyLimitItem:
    group: str
    remaining: str
    percent: int
    reset_epoch: Optional[int] = None


@dataclass
class WeeklyLimitStatus:
    items: list[WeeklyLimitItem] = field(default_factory=list)
    fetched_at: Optional[int] = None
    gemini_reset_epoch: Optional[int] = None
    reset_label: Optional[str] = None
    needs_refresh: bool = True


@dataclass
class AccountInfo:
    id: str
    name: str
    email: str
    plan: str
    is_main: bool
    logged_in: bool
    home_path: str
    weekly: WeeklyLimitStatus = field(default_factory=WeeklyLimitStatus)


@dataclass
class AgyModelInfo:
    id: str
    label: str
    group: str


@dataclass
class DiffLine:
    kind: str  # context | add | del
    text: str
    line_no: Optional[int] = None


@dataclass
class ChatToolStep:
    id: str
    name: str
    kind: str
    title: str
    summary: str
    status: str = "running"
    output: str = ""
    diff: list[DiffLine] = field(default_factory=list)


@dataclass
class ChatTurn:
    id: str
    prompt: str
    reasoning: str = ""
    response: str = ""
    tools: list[ChatToolStep] = field(default_factory=list)
    status: str = "running"
    error: Optional[str] = None
    model: str = ""
    effort: str = "medium"
    mode: str = "accept-edits"
    duration_secs: float = 0.0
    input_tokens: int = 0
    output_tokens: int = 0
    thinking_tokens: int = 0
    created_at: int = 0


@dataclass
class ConversationSummary:
    conversation_id: str
    account_id: str
    account_name: str
    title: str
    preview: str
    cwd: str
    step_count: int
    updated_at: int
    model: str
    source: str = "gui"


@dataclass
class ConversationDetail:
    conversation_id: str
    account_id: str
    account_name: str
    title: str
    cwd: str
    model: str
    effort: str
    mode: str
    updated_at: int
    turns: list[ChatTurn] = field(default_factory=list)
