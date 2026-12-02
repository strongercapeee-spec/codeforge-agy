from __future__ import annotations

import json
import os
import platform
import re
import shutil
import subprocess
import time
import uuid
from datetime import datetime
from pathlib import Path
from typing import Optional

from .models import (
    WEEKLY_COOLDOWN_SECS,
    AccountInfo,
    AgyDiscovery,
    AgyModelInfo,
    AppSettings,
    ChatToolStep,
    ChatTurn,
    CodeForgePaths,
    ConversationDetail,
    ConversationSummary,
    DiffLine,
    WeeklyLimitItem,
    WeeklyLimitStatus,
)

FALLBACK_MODELS: list[AgyModelInfo] = [
    AgyModelInfo("gemini-4-hydrogen-high", "Gemini 4 Hydrogen High", "Gemini"),
    AgyModelInfo("gemini-4-hydrogen-xhigh", "Gemini 4 Hydrogen XHigh", "Gemini"),
    AgyModelInfo("gemini-4-hydrogen-medium", "Gemini 4 Hydrogen Medium", "Gemini"),
    AgyModelInfo("gemini-4-hydrogen-low", "Gemini 4 Hydrogen Low", "Gemini"),
    AgyModelInfo("gemini-4-neon-high", "Gemini 4 Neon High", "Gemini"),
    AgyModelInfo("gemini-4-carbon-high", "Gemini 4 Carbon High", "Gemini"),
    AgyModelInfo("claude-opus-5-5-high", "Claude Opus 5.5 High", "Claude"),
    AgyModelInfo("claude-sonnet-5-5-high", "Claude Sonnet 5.5 High", "Claude"),
]

_AUTH_RE = re.compile(r"(authenticated successfully as ([^\s]+@[^\s]+)|Logging out current user)")
_ANSI_RE = re.compile(r"\x1b\[[0-9;?]*[ -/]*[@-~]")
_PCT_RE = re.compile(r"[0-9]+([.,][0-9]+)?%")
_RESET_RE = re.compile(
    r"[0-9]{4}-[0-9]{2}-[0-9]{2}(?:[T \t]+)[0-9]{2}:[0-9]{2}(?::[0-9]{2})?(?:[ \t]*(?:[Zz]|[+-][0-9]{2}:?[0-9]{2}|[A-Za-z][A-Za-z0-9_/+:-]*))?"
)


def strip_ansi(text: str) -> str:
    return _ANSI_RE.sub("", text)


def validate_account_id(account_id: str) -> None:
    if account_id == "-":
        return
    if not account_id or len(account_id) > 64 or not account_id[0].isalnum():
        raise ValueError(f"Ungueltige Account-ID: {account_id}")
    if not all(c.isalnum() or c in "-_" for c in account_id):
        raise ValueError(f"Ungueltige Account-ID: {account_id}")


class CodeForgeBackend:
    def __init__(self, paths: Optional[CodeForgePaths] = None) -> None:
        self.paths = paths or CodeForgePaths.detect()
        self.paths.ensure_dirs()

    # ------------------------------------------------------------------
    # Settings
    # ------------------------------------------------------------------
    def load_settings(self) -> AppSettings:
        f = self.paths.settings_file
        if not f.is_file():
            return AppSettings(default_cwd=str(self.paths.real_home))
        try:
            raw = json.loads(f.read_text(encoding="utf-8"))
        except Exception:
            return AppSettings(default_cwd=str(self.paths.real_home))

        return AppSettings(
            agy_path=str(raw.get("agyPath", "")),
            default_cwd=str(raw.get("defaultCwd", "")) or str(self.paths.real_home),
            dangerous_skip_permissions=bool(raw.get("dangerousSkipPermissions", False)),
            extra_args=str(raw.get("extraArgs", "")),
            windows_shell=str(raw.get("windowsShell", "powershell")),
            username=str(raw.get("username", "Paul")) or "Paul",
            default_model=str(raw.get("defaultModel", "gemini-4-hydrogen-medium")),
            default_effort=str(raw.get("defaultEffort", "medium")),
            default_mode=str(raw.get("defaultMode", "accept-edits")),
            interface_layout=str(raw.get("interfaceLayout", "engineering")),
            queued_messages=str(raw.get("queuedMessages", "queue")),
            send_key=str(raw.get("sendKey", "enter")),
            voice_volume=int(raw.get("voiceVolume", 100)),
            pinned_conversations=list(raw.get("pinnedConversations", [])),
        )

    def save_settings(self, settings: AppSettings) -> AppSettings:
        self.paths.ensure_dirs()
        payload = {
            "agyPath": settings.agy_path,
            "defaultCwd": settings.default_cwd,
            "dangerousSkipPermissions": settings.dangerous_skip_permissions,
            "extraArgs": settings.extra_args,
            "windowsShell": settings.windows_shell,
            "username": settings.username,
            "defaultModel": settings.default_model,
            "defaultEffort": settings.default_effort,
            "defaultMode": settings.default_mode,
            "interfaceLayout": settings.interface_layout,
            "queuedMessages": settings.queued_messages,
            "sendKey": settings.send_key,
            "voiceVolume": settings.voice_volume,
            "pinnedConversations": settings.pinned_conversations,
        }
        self.paths.settings_file.write_text(json.dumps(payload, indent=2), encoding="utf-8")
        return settings

    # ------------------------------------------------------------------
    # agy CLI Discovery & Isolated Environment
    # ------------------------------------------------------------------
    def discover_agy(self, custom_path: str = "") -> AgyDiscovery:
        sys_name = platform.system().lower()
        plat = "windows" if "windows" in sys_name else "macos" if "darwin" in sys_name else "linux"

        c = custom_path.strip()
        if c:
            p = Path(c)
            if p.is_file():
                return AgyDiscovery(True, str(p), "settings", plat)
            resolved = shutil.which(c)
            if resolved:
                return AgyDiscovery(True, resolved, "settings", plat)

        env_bin = os.environ.get("CODEFORGE_AGY_BIN", "").strip()
        if env_bin and Path(env_bin).is_file():
            return AgyDiscovery(True, env_bin, "env", plat)

        found = shutil.which("agy")
        if found:
            return AgyDiscovery(True, found, "PATH", plat)

        candidates: list[Path] = []
        if plat == "windows":
            for name in ("agy.exe", "agy.cmd", "agy.bat"):
                candidates.append(self.paths.real_home / ".local" / "bin" / name)
                candidates.append(self.paths.real_home / ".gemini" / "antigravity-cli" / "bin" / name)
            local_app = os.environ.get("LOCALAPPDATA", "")
            if local_app:
                candidates.append(Path(local_app) / "Programs" / "antigravity" / "agy.exe")
                candidates.append(Path(local_app) / "Programs" / "Antigravity" / "agy.exe")
        else:
            candidates.extend(
                [
                    self.paths.real_home / ".local" / "bin" / "agy",
                    self.paths.real_home / ".gemini" / "antigravity-cli" / "bin" / "agy",
                    Path("/usr/local/bin/agy"),
                    Path("/usr/bin/agy"),
                ]
            )

        for cand in candidates:
            if cand.is_file():
                return AgyDiscovery(True, str(cand), "probe", plat)

        return AgyDiscovery(False, None, "missing", plat)

    def isolated_env(self, account_id: str) -> dict[str, str]:
        env = os.environ.copy()
        if account_id == "-":
            return env
        home = self.paths.home_for(account_id)
        home.mkdir(parents=True, exist_ok=True)
        cfg = home / ".config"
        data = home / ".local" / "share"
        state = home / ".local" / "state"
        cache = home / ".cache"
        for d in (cfg, data, state, cache):
            d.mkdir(parents=True, exist_ok=True)
        env["HOME"] = str(home)
        env["USERPROFILE"] = str(home)
        env["XDG_CONFIG_HOME"] = str(cfg)
        env["XDG_DATA_HOME"] = str(data)
        env["XDG_STATE_HOME"] = str(state)
        env["XDG_CACHE_HOME"] = str(cache)
        return env

    # ------------------------------------------------------------------
    # Accounts
    # ------------------------------------------------------------------
    def _account_name(self, account_id: str) -> str:
        if account_id == "-":
            return "Hauptlogin"
        nf = self.paths.home_for(account_id) / ".codeforge-name"
        if nf.is_file():
            txt = nf.read_text(encoding="utf-8", errors="ignore").strip()
            if txt:
                return txt
        return account_id

    def _account_email(self, account_id: str) -> str:
        log_dir = self.paths.home_for(account_id) / ".gemini" / "antigravity-cli" / "log"
        if not log_dir.is_dir():
            return ""
        logs = sorted(
            [p for p in log_dir.glob("*.log") if p.is_file()],
            key=lambda p: p.stat().st_mtime,
            reverse=True,
        )[:5]
        logs.reverse()
        result = ""
        for p in logs:
            try:
                text = p.read_text(encoding="utf-8", errors="ignore")[-512_000:]
            except Exception:
                continue
            for line in text.splitlines():
                m = _AUTH_RE.search(line)
                if m:
                    if m.group(2):
                        result = m.group(2)
                    else:
                        result = ""
        return result

    def _has_token(self, account_id: str) -> bool:
        home = self.paths.home_for(account_id)
        agy_dir = home / ".gemini" / "antigravity-cli"
        for candidate in (
            agy_dir / "oauth_creds.json",
            agy_dir / "credentials.json",
            agy_dir / "auth.json",
            home / ".config" / "antigravity" / "auth.json",
        ):
            if candidate.is_file() and candidate.stat().st_size > 2:
                return True
        return bool(self._account_email(account_id))

    def _account_plan(self, account_id: str) -> str:
        pf = self.paths.home_for(account_id) / ".codeforge-plan"
        if pf.is_file():
            txt = pf.read_text(encoding="utf-8", errors="ignore").strip()
            if txt:
                return txt
        return "Pro" if self._has_token(account_id) else "Free"

    def list_accounts(self) -> list[AccountInfo]:
        accounts: list[AccountInfo] = []
        ids = ["-"]
        if self.paths.accounts_root.is_dir():
            custom_ids = sorted(
                d.name
                for d in self.paths.accounts_root.iterdir()
                if d.is_dir() and not d.name.startswith(".")
            )
            ids.extend(custom_ids)

        for aid in ids:
            accounts.append(
                AccountInfo(
                    id=aid,
                    name=self._account_name(aid),
                    email=self._account_email(aid),
                    plan=self._account_plan(aid),
                    is_main=(aid == "-"),
                    logged_in=self._has_token(aid),
                    home_path=str(self.paths.home_for(aid)),
                    weekly=self.load_weekly_status(aid),
                )
            )
        return accounts

    def create_account(self, name: str) -> AccountInfo:
        clean = name.strip()
        if not clean:
            raise ValueError("Account-Name darf nicht leer sein.")
        slug = re.sub(r"[^a-zA-Z0-9_-]+", "-", clean).strip("-").lower() or f"acc-{int(time.time())}"
        validate_account_id(slug)
        home = self.paths.home_for(slug)
        if home.exists():
            slug = f"{slug}-{str(uuid.uuid4())[:4]}"
            home = self.paths.home_for(slug)
        home.mkdir(parents=True, exist_ok=True)
        (home / ".codeforge-name").write_text(clean, encoding="utf-8")
        return AccountInfo(
            id=slug,
            name=clean,
            email="",
            plan="Free",
            is_main=False,
            logged_in=False,
            home_path=str(home),
            weekly=self.load_weekly_status(slug),
        )

    def rename_account(self, account_id: str, new_name: str) -> None:
        if account_id == "-":
            raise ValueError("Hauptlogin kann nicht umbenannt werden.")
        validate_account_id(account_id)
        clean = new_name.strip()
        if not clean:
            raise ValueError("Name darf nicht leer sein.")
        home = self.paths.home_for(account_id)
        if not home.is_dir():
            raise FileNotFoundError(f"Account nicht gefunden: {account_id}")
        (home / ".codeforge-name").write_text(clean, encoding="utf-8")

    def logout_account(self, account_id: str) -> None:
        if account_id == "-":
            raise ValueError("Hauptlogin wird nicht abgemeldet.")
        home = self.paths.home_for(account_id)
        agy_dir = home / ".gemini" / "antigravity-cli"
        for name in ("oauth_creds.json", "credentials.json", "auth.json"):
            p = agy_dir / name
            if p.is_file():
                p.unlink(missing_ok=True)

    def delete_account(self, account_id: str) -> None:
        if account_id == "-":
            raise ValueError("Hauptlogin kann nicht geloescht werden.")
        validate_account_id(account_id)
        home = self.paths.home_for(account_id)
        if home.is_dir():
            shutil.rmtree(home, ignore_errors=True)
        cache = self.paths.weekly_cache_file(account_id)
        if cache.is_file():
            cache.unlink(missing_ok=True)

    # ------------------------------------------------------------------
    # Weekly Limits
    # ------------------------------------------------------------------
    def load_weekly_status(self, account_id: str) -> WeeklyLimitStatus:
        cf = self.paths.weekly_cache_file(account_id)
        if not cf.is_file():
            return WeeklyLimitStatus(needs_refresh=True)
        try:
            raw = json.loads(cf.read_text(encoding="utf-8"))
            items = [
                WeeklyLimitItem(
                    group=str(i.get("group", "")),
                    remaining=str(i.get("remaining", "0%")),
                    percent=int(i.get("percent", 0)),
                    reset_epoch=i.get("resetEpoch"),
                )
                for i in raw.get("items", [])
            ]
            fetched_at = raw.get("fetchedAt")
            now = int(time.time())
            needs = fetched_at is None or (now - int(fetched_at)) > WEEKLY_COOLDOWN_SECS
            return WeeklyLimitStatus(
                items=items,
                fetched_at=fetched_at,
                gemini_reset_epoch=raw.get("geminiResetEpoch"),
                reset_label=raw.get("resetLabel"),
                needs_refresh=needs,
            )
        except Exception:
            return WeeklyLimitStatus(needs_refresh=True)

    def parse_weekly_lines(self, raw: str) -> list[WeeklyLimitItem]:
        out: list[WeeklyLimitItem] = []
        for raw_line in raw.splitlines():
            line = strip_ansi(raw_line)
            lower = line.lower()
            idx = lower.find("weekly limit")
            if idx <= 0:
                continue
            group = line[:idx].strip()
            rest = line[idx:]
            pm = _PCT_RE.search(rest)
            if not pm:
                continue
            remaining = pm.group(0)
            pct = max(0, min(100, round(float(remaining.rstrip("%").replace(",", ".")))))
            low_grp = group.lower()
            if low_grp.startswith("gemini"):
                group = "Gemini"
            elif "claude" in low_grp and "gpt" in low_grp:
                group = "Claude/GPT"
            elif low_grp.endswith(" models") and len(group) > 7:
                group = group[:-7].strip()
            out.append(WeeklyLimitItem(group=group, remaining=remaining, percent=pct))
        return out

    def refresh_weekly_for(self, account_id: str, settings: AppSettings) -> WeeklyLimitStatus:
        disc = self.discover_agy(settings.agy_path)
        if not disc.found or not disc.path:
            return self.load_weekly_status(account_id)
        try:
            proc = subprocess.run(
                [disc.path, "usage"],
                env=self.isolated_env(account_id),
                capture_output=True,
                text=True,
                timeout=12,
            )
            combined = (proc.stdout or "") + "\n" + (proc.stderr or "")
            items = self.parse_weekly_lines(combined)
            if items:
                now = int(time.time())
                status = WeeklyLimitStatus(
                    items=items,
                    fetched_at=now,
                    reset_label=f"Updated {datetime.now().strftime('%H:%M')}",
                    needs_refresh=False,
                )
                self.paths.weekly_cache_file(account_id).write_text(
                    json.dumps(
                        {
                            "items": [
                                {
                                    "group": i.group,
                                    "remaining": i.remaining,
                                    "percent": i.percent,
                                    "resetEpoch": i.reset_epoch,
                                }
                                for i in items
                            ],
                            "fetchedAt": now,
                            "resetLabel": status.reset_label,
                        },
                        indent=2,
                    ),
                    encoding="utf-8",
                )
                return status
        except Exception:
            pass
        return self.load_weekly_status(account_id)

    # ------------------------------------------------------------------
    # Models
    # ------------------------------------------------------------------
    def fetch_models(self, account_id: str, settings: AppSettings) -> list[AgyModelInfo]:
        disc = self.discover_agy(settings.agy_path)
        if not disc.found or not disc.path:
            return list(FALLBACK_MODELS)
        try:
            proc = subprocess.run(
                [disc.path, "models", "--json"],
                env=self.isolated_env(account_id),
                capture_output=True,
                text=True,
                timeout=8,
            )
            if proc.returncode == 0 and proc.stdout.strip().startswith("["):
                data = json.loads(proc.stdout)
                parsed = [
                    AgyModelInfo(
                        id=str(m.get("id", "")),
                        label=str(m.get("label") or m.get("id", "")),
                        group=str(m.get("group", "Models")),
                    )
                    for m in data
                    if m.get("id")
                ]
                if parsed:
                    return parsed
        except Exception:
            pass
        return list(FALLBACK_MODELS)

    # ------------------------------------------------------------------
    # Chat History
    # ------------------------------------------------------------------
    def list_conversations(self) -> list[ConversationSummary]:
        summaries: list[ConversationSummary] = []
        accounts = self.list_accounts()
        for acc in accounts:
            hdir = self.paths.chat_history_dir(acc.id)
            if not hdir.is_dir():
                continue
            for jf in hdir.glob("*.json"):
                try:
                    raw = json.loads(jf.read_text(encoding="utf-8"))
                    turns = raw.get("turns", [])
                    first_prompt = turns[0].get("prompt", "") if turns else ""
                    summaries.append(
                        ConversationSummary(
                            conversation_id=str(raw.get("conversationId") or jf.stem),
                            account_id=acc.id,
                            account_name=acc.name,
                            title=str(raw.get("title") or first_prompt[:48] or "Conversation"),
                            preview=str(first_prompt[:100]),
                            cwd=str(raw.get("cwd", "")),
                            step_count=len(turns),
                            updated_at=int(raw.get("updatedAt") or int(jf.stat().st_mtime * 1000)),
                            model=str(raw.get("model", "")),
                            source="gui",
                        )
                    )
                except Exception:
                    continue
        summaries.sort(key=lambda s: s.updated_at, reverse=True)
        return summaries

    def load_conversation(self, account_id: str, conversation_id: str) -> ConversationDetail:
        jf = self.paths.chat_history_dir(account_id) / f"{conversation_id}.json"
        if not jf.is_file():
            raise FileNotFoundError(f"Konversation nicht gefunden: {conversation_id}")
        raw = json.loads(jf.read_text(encoding="utf-8"))
        turns: list[ChatTurn] = []
        for t in raw.get("turns", []):
            tools: list[ChatToolStep] = []
            for ts in t.get("tools", []):
                diffs = [
                    DiffLine(kind=d.get("kind", "context"), text=d.get("text", ""), line_no=d.get("lineNo"))
                    for d in ts.get("diff", [])
                ]
                tools.append(
                    ChatToolStep(
                        id=str(ts.get("id", "")),
                        name=str(ts.get("name", "")),
                        kind=str(ts.get("kind", "exec")),
                        title=str(ts.get("title", "")),
                        summary=str(ts.get("summary", "")),
                        status=str(ts.get("status", "done")),
                        output=str(ts.get("output", "")),
                        diff=diffs,
                    )
                )
            turns.append(
                ChatTurn(
                    id=str(t.get("id", "")),
                    prompt=str(t.get("prompt", "")),
                    reasoning=str(t.get("reasoning", "")),
                    response=str(t.get("response", "")),
                    tools=tools,
                    status=str(t.get("status", "done")),
                    error=t.get("error"),
                    model=str(t.get("model", "")),
                    effort=str(t.get("effort", "medium")),
                    mode=str(t.get("mode", "accept-edits")),
                    duration_secs=float(t.get("durationSecs", 0.0)),
                    input_tokens=int(t.get("inputTokens", 0)),
                    output_tokens=int(t.get("outputTokens", 0)),
                    thinking_tokens=int(t.get("thinkingTokens", 0)),
                    created_at=int(t.get("createdAt", 0)),
                )
            )
        return ConversationDetail(
            conversation_id=str(raw.get("conversationId") or conversation_id),
            account_id=account_id,
            account_name=self._account_name(account_id),
            title=str(raw.get("title", "Conversation")),
            cwd=str(raw.get("cwd", "")),
            model=str(raw.get("model", "")),
            effort=str(raw.get("effort", "medium")),
            mode=str(raw.get("mode", "accept-edits")),
            updated_at=int(raw.get("updatedAt", 0)),
            turns=turns,
        )

    def save_conversation(self, detail: ConversationDetail) -> None:
        hdir = self.paths.chat_history_dir(detail.account_id)
        hdir.mkdir(parents=True, exist_ok=True)
        jf = hdir / f"{detail.conversation_id}.json"
        payload = {
            "conversationId": detail.conversation_id,
            "accountId": detail.account_id,
            "accountName": detail.account_name,
            "title": detail.title,
            "cwd": detail.cwd,
            "model": detail.model,
            "effort": detail.effort,
            "mode": detail.mode,
            "updatedAt": detail.updated_at or int(time.time() * 1000),
            "turns": [
                {
                    "id": t.id,
                    "prompt": t.prompt,
                    "reasoning": t.reasoning,
                    "response": t.response,
                    "tools": [
                        {
                            "id": ts.id,
                            "name": ts.name,
                            "kind": ts.kind,
                            "title": ts.title,
                            "summary": ts.summary,
                            "status": ts.status,
                            "output": ts.output,
                            "diff": [
                                {"kind": d.kind, "text": d.text, "lineNo": d.line_no}
                                for d in ts.diff
                            ],
                        }
                        for ts in t.tools
                    ],
                    "status": t.status,
                    "error": t.error,
                    "model": t.model,
                    "effort": t.effort,
                    "mode": t.mode,
                    "durationSecs": t.duration_secs,
                    "inputTokens": t.input_tokens,
                    "outputTokens": t.output_tokens,
                    "thinkingTokens": t.thinking_tokens,
                    "createdAt": t.created_at,
                }
                for t in detail.turns
            ],
        }
        jf.write_text(json.dumps(payload, indent=2), encoding="utf-8")

    def delete_conversation(self, account_id: str, conversation_id: str) -> None:
        jf = self.paths.chat_history_dir(account_id) / f"{conversation_id}.json"
        if jf.is_file():
            jf.unlink(missing_ok=True)
