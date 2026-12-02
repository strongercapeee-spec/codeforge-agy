from __future__ import annotations

import json
import os
import pty
import signal
import subprocess
import time
import uuid
from pathlib import Path
from typing import Optional

from PySide6.QtCore import QSocketNotifier, Qt, QThread, Signal
from PySide6.QtGui import QFont, QKeyEvent, QTextCursor
from PySide6.QtWidgets import (
    QHBoxLayout,
    QLabel,
    QPlainTextEdit,
    QPushButton,
    QVBoxLayout,
    QWidget,
)

from .backend import CodeForgeBackend, strip_ansi
from .models import AppSettings, ChatToolStep, ChatTurn


class HeadlessTurnWorker(QThread):
    event_received = Signal(str, str, dict)  # pane_id, turn_id, event
    turn_finished = Signal(str, str, object)  # pane_id, turn_id, ChatTurn

    def __init__(
        self,
        backend: CodeForgeBackend,
        settings: AppSettings,
        pane_id: str,
        account_id: str,
        cwd: str,
        prompt: str,
        model: str,
        effort: str,
        mode: str,
        conversation_id: Optional[str] = None,
    ) -> None:
        super().__init__()
        self.backend = backend
        self.settings = settings
        self.pane_id = pane_id
        self.account_id = account_id
        self.cwd = cwd
        self.prompt = prompt
        self.model = model
        self.effort = effort
        self.mode = mode
        self.conversation_id = conversation_id
        self.turn_id = str(uuid.uuid4())
        self._aborted = False
        self._proc: Optional[subprocess.Popen[str]] = None

    def abort(self) -> None:
        self._aborted = True
        if self._proc and self._proc.poll() is None:
            try:
                self._proc.terminate()
            except Exception:
                pass

    def run(self) -> None:
        started = time.monotonic()
        turn = ChatTurn(
            id=self.turn_id,
            prompt=self.prompt,
            model=self.model,
            effort=self.effort,
            mode=self.mode,
            status="running",
            created_at=int(time.time() * 1000),
        )

        disc = self.backend.discover_agy(self.settings.agy_path)
        if not disc.found or not disc.path:
            turn.status = "error"
            turn.error = "`agy` CLI wurde nicht gefunden. Bitte in Settings > General pruefen."
            self.turn_finished.emit(self.pane_id, self.turn_id, turn)
            return

        work_dir = Path(self.cwd) if self.cwd and Path(self.cwd).is_dir() else self.settings.resolved_cwd(self.backend.paths)

        args = [disc.path, "--output-format", "stream-json"]
        model_id = self.model.strip()
        if model_id and model_id != "default":
            args.extend(["--model", model_id])
        # Models with effort baked into their ID (e.g. *-high, *-medium) reject --effort.
        has_baked_effort = any(model_id.endswith(suf) for suf in ("-low", "-medium", "-high", "-xhigh", "-max"))
        if self.effort.strip() and not has_baked_effort:
            args.extend(["--effort", self.effort.strip()])
        if self.conversation_id:
            args.extend(["--conversation", self.conversation_id])

        mode_val = self.mode.strip()
        if mode_val == "bypass":
            args.append("--dangerously-skip-permissions")
        elif mode_val in ("accept-edits", "acceptEdits"):
            args.extend(["--mode", "accept-edits"])
        elif mode_val in ("plan", "auto"):
            args.extend(["--mode", mode_val])

        args.append(f"-p={self.prompt}")

        try:
            env = self.backend.isolated_env(self.account_id)
            env["NO_COLOR"] = "1"
            env["FORCE_COLOR"] = "0"

            self._proc = subprocess.Popen(
                args,
                cwd=str(work_dir),
                env=env,
                stdin=subprocess.DEVNULL,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
                bufsize=1,
            )

            assert self._proc.stdout is not None
            for raw_line in self._proc.stdout:
                if self._aborted:
                    break
                line = raw_line.strip()
                if not line:
                    continue
                try:
                    ev = json.loads(line)
                except json.JSONDecodeError:
                    clean = strip_ansi(line)
                    if clean:
                        turn.response += clean + "\n"
                        self.event_received.emit(self.pane_id, self.turn_id, {"type": "text", "text": clean + "\n"})
                    continue

                cid = ev.get("conversation_id") or ev.get("conversationId")
                if cid and not self.conversation_id:
                    self.conversation_id = str(cid)
                    self.event_received.emit(self.pane_id, self.turn_id, {"type": "init", "conversationId": str(cid)})

                ev_name = str(ev.get("event") or ev.get("type") or "")

                if ev_name == "init":
                    if cid:
                        self.conversation_id = str(cid)
                        self.event_received.emit(self.pane_id, self.turn_id, {"type": "init", "conversationId": str(cid)})

                elif ev_name == "step_update" and isinstance(ev.get("step_update"), dict):
                    su = ev["step_update"]
                    su_cid = su.get("conversation_id")
                    if su_cid:
                        self.conversation_id = str(su_cid)
                        self.event_received.emit(self.pane_id, self.turn_id, {"type": "init", "conversationId": str(su_cid)})

                    usage = su.get("usage")
                    if isinstance(usage, dict):
                        turn.input_tokens = int(usage.get("input_tokens", turn.input_tokens))
                        turn.output_tokens = int(usage.get("output_tokens", turn.output_tokens))
                        turn.thinking_tokens = int(usage.get("thinking_tokens", turn.thinking_tokens))
                        self.event_received.emit(
                            self.pane_id,
                            self.turn_id,
                            {
                                "type": "usage",
                                "inputTokens": turn.input_tokens,
                                "outputTokens": turn.output_tokens,
                                "thinkingTokens": turn.thinking_tokens,
                            },
                        )

                    step_type = str(su.get("step_type", ""))
                    state = str(su.get("state", ""))
                    step_idx = su.get("step_index", 0)

                    if step_type == "agent_response":
                        think_d = str(su.get("thinking_delta") or "")
                        if think_d:
                            turn.reasoning += think_d
                            self.event_received.emit(self.pane_id, self.turn_id, {"type": "reasoning", "text": think_d})
                        txt_d = str(su.get("text_delta") or "")
                        if txt_d:
                            turn.response += txt_d
                            self.event_received.emit(self.pane_id, self.turn_id, {"type": "text", "text": txt_d})

                    elif step_type in ("thinking", "reasoning"):
                        think_d = str(su.get("thinking_delta") or su.get("text_delta") or "")
                        if think_d:
                            turn.reasoning += think_d
                            self.event_received.emit(self.pane_id, self.turn_id, {"type": "reasoning", "text": think_d})

                    elif step_type == "tool":
                        tool_info = su.get("tool_info") if isinstance(su.get("tool_info"), dict) else {}
                        t_name = str(su.get("tool_name") or tool_info.get("name") or "tool")
                        t_id = f"agy-step-{step_idx}"
                        if state == "ACTIVE":
                            step = ChatToolStep(
                                id=t_id,
                                name=t_name,
                                kind="exec",
                                title=t_name,
                                summary=json.dumps(tool_info.get("parameters", ""))[:120] if tool_info.get("parameters") else "Running...",
                                status="running",
                            )
                            turn.tools.append(step)
                            self.event_received.emit(self.pane_id, self.turn_id, {"type": "tool_start", "tool": step})
                        elif state == "DONE":
                            out_txt = str(tool_info.get("output") or "")[:20000]
                            status_str = "error" if tool_info.get("error") else "done"
                            for t in turn.tools:
                                if t.id == t_id:
                                    t.status = status_str
                                    t.output = out_txt
                            self.event_received.emit(
                                self.pane_id,
                                self.turn_id,
                                {"type": "tool_done", "id": t_id, "status": status_str, "output": out_txt},
                            )

                elif ev_name == "result":
                    res = ev.get("result")
                    if isinstance(res, dict):
                        res_cid = res.get("conversation_id")
                        if res_cid:
                            self.conversation_id = str(res_cid)
                            self.event_received.emit(self.pane_id, self.turn_id, {"type": "init", "conversationId": str(res_cid)})
                        usage = res.get("usage")
                        if isinstance(usage, dict):
                            turn.input_tokens = int(usage.get("input_tokens", turn.input_tokens))
                            turn.output_tokens = int(usage.get("output_tokens", turn.output_tokens))
                            turn.thinking_tokens = int(usage.get("thinking_tokens", turn.thinking_tokens))
                            self.event_received.emit(
                                self.pane_id,
                                self.turn_id,
                                {
                                    "type": "usage",
                                    "inputTokens": turn.input_tokens,
                                    "outputTokens": turn.output_tokens,
                                    "thinkingTokens": turn.thinking_tokens,
                                },
                            )
                        if res.get("error"):
                            turn.error = str(res["error"])
                            self.event_received.emit(self.pane_id, self.turn_id, {"type": "error", "message": turn.error})
                        elif not turn.response and isinstance(res.get("response"), str):
                            turn.response = res["response"]
                            self.event_received.emit(self.pane_id, self.turn_id, {"type": "text", "text": turn.response})
                    elif isinstance(res, str) and not turn.response:
                        turn.response = res
                        self.event_received.emit(self.pane_id, self.turn_id, {"type": "text", "text": turn.response})

                elif ev_name == "error":
                    turn.error = str(ev.get("message") or ev.get("error") or "Unknown error")
                    self.event_received.emit(self.pane_id, self.turn_id, {"type": "error", "message": turn.error})

            rc = self._proc.wait()
            stderr_txt = self._proc.stderr.read().strip() if self._proc.stderr else ""
            if self._aborted:
                turn.status = "aborted"
            elif rc != 0 and not turn.response and not turn.error:
                turn.status = "error"
                turn.error = stderr_txt or f"agy exited with code {rc}"
            else:
                turn.status = "done"
        except Exception as exc:
            turn.status = "error"
            turn.error = str(exc)

        turn.duration_secs = round(time.monotonic() - started, 2)
        self.turn_finished.emit(self.pane_id, self.turn_id, turn)


class _TerminalConsole(QPlainTextEdit):
    data_typed = Signal(bytes)

    def keyPressEvent(self, event: QKeyEvent) -> None:
        if event.modifiers() & Qt.KeyboardModifier.ControlModifier:
            key = event.key()
            if key == Qt.Key.Key_C:
                self.data_typed.emit(b"\x03")
                return
            if key == Qt.Key.Key_D:
                self.data_typed.emit(b"\x04")
                return
            if key == Qt.Key.Key_L:
                self.clear()
                self.data_typed.emit(b"\x0c")
                return

        if event.key() in (Qt.Key.Key_Return, Qt.Key.Key_Enter):
            self.data_typed.emit(b"\r")
            return
        if event.key() == Qt.Key.Key_Backspace:
            self.data_typed.emit(b"\x7f")
            return
        if event.key() == Qt.Key.Key_Tab:
            self.data_typed.emit(b"\t")
            return
        if event.key() == Qt.Key.Key_Up:
            self.data_typed.emit(b"\x1b[A")
            return
        if event.key() == Qt.Key.Key_Down:
            self.data_typed.emit(b"\x1b[B")
            return
        txt = event.text()
        if txt:
            self.data_typed.emit(txt.encode("utf-8", errors="ignore"))


class PtyTerminalWidget(QWidget):
    closed = Signal(str)

    def __init__(
        self,
        pane_id: str,
        backend: CodeForgeBackend,
        settings: AppSettings,
        account_id: str,
        account_name: str,
        cwd: str,
        parent: Optional[QWidget] = None,
    ) -> None:
        super().__init__(parent)
        self.pane_id = pane_id
        self.backend = backend
        self.settings = settings
        self.account_id = account_id
        self.account_name = account_name
        self.cwd = cwd
        self._master_fd: Optional[int] = None
        self._pid: Optional[int] = None
        self._notifier: Optional[QSocketNotifier] = None

        root = QVBoxLayout(self)
        root.setContentsMargins(0, 0, 0, 0)
        root.setSpacing(0)

        header = QWidget()
        header.setFixedHeight(36)
        header.setStyleSheet("background: #141416; border-bottom: 1px solid rgba(255,255,255,0.06);")
        hl = QHBoxLayout(header)
        hl.setContentsMargins(12, 0, 8, 0)
        self._title_lbl = QLabel(f"Terminal · {account_name} · {Path(cwd).name or cwd}")
        self._title_lbl.setStyleSheet("color: #d4d4d8; font-size: 12px; font-weight: 500; border: none;")
        hl.addWidget(self._title_lbl)
        hl.addStretch()

        restart_btn = QPushButton("Restart")
        restart_btn.setStyleSheet(
            "QPushButton { background: #232327; color: #e4e4e7; border: 1px solid rgba(255,255,255,0.08); border-radius: 6px; padding: 3px 10px; font-size: 11px; }"
            "QPushButton:hover { background: #2c2c31; }"
        )
        restart_btn.clicked.connect(self.restart)
        hl.addWidget(restart_btn)

        close_btn = QPushButton("✕")
        close_btn.setFixedSize(24, 24)
        close_btn.setStyleSheet(
            "QPushButton { background: transparent; color: #a1a1aa; border: none; border-radius: 6px; font-size: 12px; }"
            "QPushButton:hover { background: rgba(239,68,68,0.2); color: #fca5a5; }"
        )
        close_btn.clicked.connect(self.close_session)
        hl.addWidget(close_btn)
        root.addWidget(header)

        self._console = _TerminalConsole()
        self._console.setReadOnly(True)
        font = QFont("JetBrains Mono, Fira Code, Consolas, monospace", 10)
        self._console.setFont(font)
        self._console.setStyleSheet(
            "QPlainTextEdit { background: #0b0b0d; color: #e4e4e7; border: none; padding: 10px; }"
        )
        self._console.data_typed.connect(self._write_pty)
        root.addWidget(self._console)

        self._start_pty()

    def _start_pty(self) -> None:
        self._cleanup_pty()
        disc = self.backend.discover_agy(self.settings.agy_path)
        cmd = [disc.path] if disc.found and disc.path else [os.environ.get("SHELL", "/bin/bash")]
        if disc.found and disc.path and self.settings.dangerous_skip_permissions:
            cmd.append("--dangerously-skip-permissions")

        work_dir = self.cwd if Path(self.cwd).is_dir() else str(self.backend.paths.real_home)
        env = self.backend.isolated_env(self.account_id)
        env.setdefault("TERM", "xterm-256color")

        master_fd, slave_fd = pty.openpty()
        pid = os.fork()
        if pid == 0:
            os.setsid()
            os.dup2(slave_fd, 0)
            os.dup2(slave_fd, 1)
            os.dup2(slave_fd, 2)
            os.close(master_fd)
            os.close(slave_fd)
            os.chdir(work_dir)
            os.execvpe(cmd[0], cmd, env)
        else:
            os.close(slave_fd)
            self._master_fd = master_fd
            self._pid = pid
            os.set_blocking(master_fd, False)
            self._notifier = QSocketNotifier(master_fd, QSocketNotifier.Type.Read, self)
            self._notifier.activated.connect(self._read_pty)

    def _read_pty(self) -> None:
        if self._master_fd is None:
            return
        try:
            data = os.read(self._master_fd, 8192)
            if not data:
                self._cleanup_pty()
                self._console.appendPlainText("\n[Process exited]")
                return
            clean = strip_ansi(data.decode("utf-8", errors="replace")).replace("\r\n", "\n").replace("\r", "")
            self._console.moveCursor(QTextCursor.MoveOperation.End)
            self._console.insertPlainText(clean)
            self._console.moveCursor(QTextCursor.MoveOperation.End)
        except BlockingIOError:
            pass
        except OSError:
            self._cleanup_pty()

    def _write_pty(self, data: bytes) -> None:
        if self._master_fd is not None:
            try:
                os.write(self._master_fd, data)
            except OSError:
                pass

    def restart(self) -> None:
        self._console.clear()
        self._start_pty()

    def _cleanup_pty(self) -> None:
        if self._notifier:
            self._notifier.setEnabled(False)
            self._notifier.deleteLater()
            self._notifier = None
        if self._master_fd is not None:
            try:
                os.close(self._master_fd)
            except OSError:
                pass
            self._master_fd = None
        if self._pid is not None:
            try:
                os.kill(self._pid, signal.SIGTERM)
                os.waitpid(self._pid, os.WNOHANG)
            except OSError:
                pass
            self._pid = None

    def close_session(self) -> None:
        self._cleanup_pty()
        self.closed.emit(self.pane_id)
