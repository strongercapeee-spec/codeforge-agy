import { open } from '@tauri-apps/plugin-dialog';
import {
  ArrowRight,
  Brain,
  ChevronDown,
  ChevronRight,
  Lock,
  Maximize2,
  Minimize2,
  Monitor,
  MoreHorizontal,
  Plus,
  Square,
  Terminal as TerminalIcon,
  X,
} from 'lucide-react';
import { useEffect, useRef, useState, type KeyboardEvent } from 'react';
import type { AccountInfo, AgyModelInfo, ChatToolStep, ChatTurn } from '../types';
import { MarkdownView } from './MarkdownView';

export interface ChatPaneState {
  paneId: string;
  kind: 'chat';
  accountId: string;
  accountName: string;
  cwd: string;
  title: string;
  conversationId: string | null;
  model: string;
  effort: string;
  mode: string;
  turns: ChatTurn[];
  activeTurnId: string | null;
  startedTurnAt: number | null;
}

const EFFORTS = [
  { id: 'low', label: 'Low' },
  { id: 'medium', label: 'Medium' },
  { id: 'high', label: 'High' },
  { id: 'xhigh', label: 'XHigh' },
  { id: 'max', label: 'Max' },
] as const;

const MODES = [
  { id: 'accept-edits', label: 'Default' },
  { id: 'auto', label: 'Auto' },
  { id: 'plan', label: 'Plan' },
  { id: 'bypass', label: 'Bypass' },
] as const;

function formatTokens(n: number): string {
  if (!n) return '0';
  if (n >= 1000) return `${(n / 1000).toFixed(1)}k`;
  return String(n);
}

/** Antigravity arch/ribbon emblem matching the centered empty-state logo. */
export function AntigravityArchLogo({ size = 56, className = '' }: { size?: number; className?: string }) {
  return (
    <svg
      width={size}
      height={size}
      viewBox="0 0 64 64"
      fill="none"
      className={className}
      aria-hidden="true"
    >
      <defs>
        <linearGradient id="agy-arch-grad" x1="32" y1="8" x2="32" y2="56" gradientUnits="userSpaceOnUse">
          <stop offset="0%" stopColor="#3f3f46" />
          <stop offset="55%" stopColor="#27272a" />
          <stop offset="100%" stopColor="#18181b" />
        </linearGradient>
      </defs>
      <path
        d="M32 10C25.5 10 21.8 16.4 17.8 29.2C14.5 39.8 11.2 46.8 8.2 50.6C7.1 52 8.1 53.6 9.8 53.3C15.4 52.3 20.6 47.2 24.4 39.6C26.7 35 29.1 32.8 32 32.8C34.9 32.8 37.3 35 39.6 39.6C43.4 47.2 48.6 52.3 54.2 53.3C55.9 53.6 56.9 52 55.8 50.6C52.8 46.8 49.5 39.8 46.2 29.2C42.2 16.4 38.5 10 32 10Z"
        fill="url(#agy-arch-grad)"
      />
    </svg>
  );
}

function ToolStepView({ tool }: { tool: ChatToolStep }) {
  const [expanded, setExpanded] = useState(tool.diff.length > 0);
  const dotColor =
    tool.status === 'error'
      ? 'bg-red-400'
      : tool.status === 'running'
        ? 'bg-blue-400 animate-pulse'
        : 'bg-emerald-400';

  const hasDetails = tool.diff.length > 0 || tool.output.trim().length > 0;

  return (
    <div className="space-y-1 font-mono text-[12px]">
      <button
        type="button"
        onClick={() => hasDetails && setExpanded((v) => !v)}
        className="flex w-full items-center gap-2 text-left hover:opacity-90"
      >
        <span className={`h-2 w-2 shrink-0 rounded-full ${dotColor}`} />
        <span className="truncate font-semibold text-zinc-100">{tool.title}</span>
        {hasDetails && (
          <span className="ml-auto text-zinc-500">
            {expanded ? <ChevronDown className="h-3.5 w-3.5" /> : <ChevronRight className="h-3.5 w-3.5" />}
          </span>
        )}
      </button>

      <div className="flex items-start gap-2 pl-1 text-[11.5px] text-zinc-400">
        <span className="select-none text-zinc-600">└</span>
        <span className="truncate">
          {tool.status === 'running'
            ? tool.summary || 'Running...'
            : tool.diff.length > 0
              ? `${tool.summary} (${tool.diff.filter((d) => d.kind === 'add').length} + / ${tool.diff.filter((d) => d.kind === 'del').length} -)`
              : tool.summary}
        </span>
      </div>

      {expanded && tool.diff.length > 0 && (
        <div className="ml-3 overflow-hidden rounded-lg border border-white/[0.07] bg-[#111113]">
          {tool.diff.map((d, idx) => (
            <div
              key={idx}
              className={`flex gap-3 px-2.5 py-0.5 text-[11.5px] leading-5 ${
                d.kind === 'add'
                  ? 'bg-emerald-500/15 text-emerald-200'
                  : d.kind === 'del'
                    ? 'bg-red-500/12 text-red-300'
                    : 'text-zinc-400'
              }`}
            >
              <span className="w-7 shrink-0 select-none text-right text-zinc-500">
                {d.lineNo ?? ''}
              </span>
              <span className="w-3 shrink-0 select-none">
                {d.kind === 'add' ? '+' : d.kind === 'del' ? '-' : ' '}
              </span>
              <span className="min-w-0 flex-1 whitespace-pre-wrap break-all">{d.text}</span>
            </div>
          ))}
        </div>
      )}

      {expanded && tool.diff.length === 0 && tool.output.trim().length > 0 && (
        <pre className="ml-3 max-h-44 overflow-auto rounded-lg border border-white/[0.07] bg-[#111113] p-2.5 text-[11px] leading-relaxed text-zinc-300">
          {tool.output.trim()}
        </pre>
      )}
    </div>
  );
}

function ReasoningBlock({ reasoning, active }: { reasoning: string; active: boolean }) {
  const [openReasoning, setOpenReasoning] = useState(false);
  if (!reasoning.trim()) return null;

  return (
    <div className="rounded-lg border border-white/[0.06] bg-white/[0.02] px-3 py-1.5">
      <button
        type="button"
        onClick={() => setOpenReasoning((v) => !v)}
        className="flex w-full items-center gap-2 text-left text-[11px] text-zinc-400 hover:text-zinc-200"
      >
        <Brain className={`h-3.5 w-3.5 text-blue-400 ${active ? 'animate-pulse' : ''}`} />
        <span>{active ? 'Thinking...' : 'Thought process'}</span>
        <span className="ml-auto">
          {openReasoning ? <ChevronDown className="h-3.5 w-3.5" /> : <ChevronRight className="h-3.5 w-3.5" />}
        </span>
      </button>
      {openReasoning && (
        <pre className="mt-1.5 max-h-48 overflow-auto whitespace-pre-wrap font-mono text-[11px] leading-relaxed text-zinc-400">
          {reasoning}
        </pre>
      )}
    </div>
  );
}

interface ChatPaneProps {
  pane: ChatPaneState;
  username: string;
  accounts: AccountInfo[];
  models: AgyModelInfo[];
  active: boolean;
  maximized: boolean;
  canMaximize: boolean;
  showPaneHeader: boolean;
  onFocus: () => void;
  onSend: (prompt: string) => void;
  onAbort: () => void;
  onUpdatePane: (patch: Partial<ChatPaneState>) => void;
  onAddPane: () => void;
  onToggleMaximize: () => void;
  onClose: () => void;
  onOpenTerminal: () => void;
}

export function ChatPane({
  pane,
  username,
  accounts,
  models,
  active,
  maximized,
  canMaximize,
  showPaneHeader,
  onFocus,
  onSend,
  onAbort,
  onUpdatePane,
  onAddPane,
  onToggleMaximize,
  onClose,
  onOpenTerminal,
}: ChatPaneProps) {
  const [input, setInput] = useState('');
  const [elapsed, setElapsed] = useState(0);
  const [menuOpen, setMenuOpen] = useState(false);
  const [accountPickerOpen, setAccountPickerOpen] = useState(false);
  const scrollRef = useRef<HTMLDivElement | null>(null);
  const textareaRef = useRef<HTMLTextAreaElement | null>(null);

  const running = Boolean(pane.activeTurnId);
  const runningTurn = running
    ? pane.turns.find((t) => t.id === pane.activeTurnId) ?? pane.turns[pane.turns.length - 1]
    : null;

  useEffect(() => {
    if (!running || !pane.startedTurnAt) {
      setElapsed(0);
      return;
    }
    const tick = () => setElapsed(Math.max(0, Math.floor((Date.now() - pane.startedTurnAt!) / 1000)));
    tick();
    const id = setInterval(tick, 1000);
    return () => clearInterval(id);
  }, [running, pane.startedTurnAt]);

  useEffect(() => {
    const el = scrollRef.current;
    if (el) {
      el.scrollTop = el.scrollHeight;
    }
  }, [pane.turns]);

  useEffect(() => {
    if (!running) return;
    const onKey = (e: globalThis.KeyboardEvent) => {
      if (e.key === 'Escape' && active) {
        onAbort();
      }
    };
    window.addEventListener('keydown', onKey);
    return () => window.removeEventListener('keydown', onKey);
  }, [running, active, onAbort]);

  const cycleMode = () => {
    const idx = MODES.findIndex((m) => m.id === pane.mode);
    const next = MODES[(idx + 1) % MODES.length];
    onUpdatePane({ mode: next.id });
  };

  const handleKeyDown = (e: KeyboardEvent<HTMLTextAreaElement>) => {
    if (e.key === 'Tab' && e.shiftKey) {
      e.preventDefault();
      cycleMode();
      return;
    }
    if (e.key === 'Enter' && !e.shiftKey) {
      e.preventDefault();
      if (!running && input.trim()) {
        onSend(input.trim());
        setInput('');
      }
    }
  };

  const pickCwd = async () => {
    const selected = await open({ directory: true, multiple: false });
    if (typeof selected === 'string') {
      onUpdatePane({ cwd: selected });
    }
  };

  const currentModeObj = MODES.find((m) => m.id === pane.mode) ?? MODES[0];
  const groupedModels = models.reduce<Record<string, AgyModelInfo[]>>((acc, m) => {
    const g = m.group || 'Other';
    if (!acc[g]) acc[g] = [];
    acc[g].push(m);
    return acc;
  }, {});

  const folderLabel = pane.cwd.split(/[\\/]/).filter(Boolean).pop() || 'No Project';
  const greetingName = username.trim() || pane.accountName || 'there';
  const isEmpty = pane.turns.length === 0 && !running;

  const composerCard = (
    <div className="relative mx-auto w-full max-w-[660px] rounded-2xl border border-white/[0.08] bg-[#17171a] p-1.5 shadow-[0_12px_40px_rgba(0,0,0,0.45)]">
      {/* Top context bar: This Computer + Project/CWD + Account */}
      <div className="flex items-center justify-between gap-2 px-2.5 py-1.5 text-[12px] text-zinc-400">
        <div className="flex min-w-0 items-center gap-3">
          <button
            type="button"
            onClick={(e) => {
              e.stopPropagation();
              setAccountPickerOpen((v) => !v);
            }}
            className="inline-flex items-center gap-1.5 rounded px-1 py-0.5 transition-colors hover:bg-white/[0.05] hover:text-zinc-200"
            title="Account wechseln"
          >
            <Monitor className="h-3.5 w-3.5 text-zinc-400" />
            <span className="truncate">{pane.accountName || 'This Computer'}</span>
            <ChevronDown className="h-3 w-3 text-zinc-500" />
          </button>

          <button
            type="button"
            onClick={() => void pickCwd()}
            title={pane.cwd}
            className="inline-flex min-w-0 items-center gap-1 rounded px-1 py-0.5 transition-colors hover:bg-white/[0.05] hover:text-zinc-200"
          >
            <span className="truncate">{folderLabel}</span>
            <ChevronDown className="h-3 w-3 shrink-0 text-zinc-500" />
          </button>
        </div>

        <select
          value={pane.effort}
          onChange={(e) => onUpdatePane({ effort: e.target.value })}
          title="Reasoning Effort"
          className="cursor-pointer rounded bg-transparent px-1.5 py-0.5 text-[11px] text-zinc-500 transition-colors hover:text-zinc-200 focus:outline-none"
        >
          {EFFORTS.map((eff) => (
            <option key={eff.id} value={eff.id} className="bg-[#18181b] text-zinc-200">
              {eff.label}
            </option>
          ))}
        </select>
      </div>

      {accountPickerOpen && (
        <div
          onClick={(e) => e.stopPropagation()}
          className="absolute bottom-full left-2 z-30 mb-1.5 w-56 rounded-xl border border-white/[0.1] bg-[#18181b] p-1.5 shadow-2xl"
        >
          <div className="px-2 py-1 text-[10px] font-medium tracking-wider text-zinc-500 uppercase">
            Account
          </div>
          {accounts.map((acc) => (
            <button
              key={acc.id}
              type="button"
              onClick={() => {
                onUpdatePane({
                  accountId: acc.id,
                  accountName: acc.name,
                  conversationId: null,
                });
                setAccountPickerOpen(false);
              }}
              className={`flex w-full items-center justify-between rounded-lg px-2 py-1.5 text-left text-xs ${
                acc.id === pane.accountId
                  ? 'bg-white/[0.08] text-white'
                  : 'text-zinc-300 hover:bg-white/[0.05]'
              }`}
            >
              <span className="truncate">{acc.name}</span>
              {acc.email && <span className="truncate text-[10px] text-zinc-500">{acc.email}</span>}
            </button>
          ))}
        </div>
      )}

      {/* Inner rounded composer box */}
      <div className="rounded-xl border border-white/[0.06] bg-[#1f1f23] px-3.5 pt-3 pb-2.5">
        <textarea
          ref={textareaRef}
          rows={1}
          value={input}
          onChange={(e) => setInput(e.target.value)}
          onKeyDown={handleKeyDown}
          placeholder="Ask anything, @ to mention, / for actions"
          className="max-h-36 min-h-[26px] w-full resize-none bg-transparent text-[13.5px] leading-relaxed text-zinc-100 placeholder-zinc-500 focus:outline-none"
        />

        <div className="mt-2.5 flex items-center justify-between gap-2">
          <div className="flex min-w-0 items-center gap-1.5">
            <button
              type="button"
              onClick={onOpenTerminal}
              title="Als Terminal oeffnen"
              className="inline-flex h-7 w-7 shrink-0 items-center justify-center rounded-lg text-zinc-400 transition-colors hover:bg-white/[0.06] hover:text-zinc-100"
            >
              <Plus className="h-4 w-4" />
            </button>

            <div className="relative flex items-center">
              <select
                value={pane.model}
                onChange={(e) => onUpdatePane({ model: e.target.value })}
                title="Modell waehlen"
                className="max-w-[230px] cursor-pointer appearance-none rounded-lg bg-transparent py-1 pr-5 pl-1.5 text-[12.5px] font-medium text-zinc-300 transition-colors hover:bg-white/[0.05] hover:text-white focus:outline-none"
              >
                {Object.entries(groupedModels).map(([group, list]) => (
                  <optgroup key={group} label={group} className="bg-[#18181b] text-zinc-400">
                    {list.map((m) => (
                      <option key={m.id} value={m.id} className="bg-[#18181b] text-zinc-100">
                        {m.label}
                      </option>
                    ))}
                  </optgroup>
                ))}
                {!models.some((m) => m.id === pane.model) && pane.model && (
                  <option value={pane.model} className="bg-[#18181b] text-zinc-100">
                    {pane.model}
                  </option>
                )}
              </select>
              <ChevronDown className="pointer-events-none -ml-4 h-3.5 w-3.5 text-zinc-500" />
            </div>
          </div>

          <div className="flex shrink-0 items-center gap-1.5">
            <button
              type="button"
              onClick={cycleMode}
              title="Berechtigungsmodus wechseln (Shift+Tab)"
              className="inline-flex items-center gap-1.5 rounded-lg px-2 py-1 text-[12px] text-zinc-400 transition-colors hover:bg-white/[0.06] hover:text-zinc-200"
            >
              <Lock className="h-3.5 w-3.5 text-zinc-400" />
              <span>{currentModeObj.label}</span>
              <ChevronDown className="h-3 w-3 text-zinc-500" />
            </button>

            {running ? (
              <button
                type="button"
                onClick={onAbort}
                title="Abbrechen (Esc)"
                className="inline-flex h-7 w-7 items-center justify-center rounded-full bg-red-500/90 text-white transition-colors hover:bg-red-500"
              >
                <Square className="h-3 w-3 fill-current" />
              </button>
            ) : (
              <button
                type="button"
                disabled={!input.trim()}
                onClick={() => {
                  if (input.trim()) {
                    onSend(input.trim());
                    setInput('');
                  }
                }}
                title="Senden"
                className="inline-flex h-7 w-7 items-center justify-center rounded-full bg-[#3b82f6] text-white transition-colors hover:bg-[#2563eb] disabled:bg-[#27272a] disabled:text-zinc-500"
              >
                <ArrowRight className="h-4 w-4" />
              </button>
            )}
          </div>
        </div>
      </div>
    </div>
  );

  return (
    <div
      onMouseDown={onFocus}
      onClick={() => {
        if (menuOpen) setMenuOpen(false);
        if (accountPickerOpen) setAccountPickerOpen(false);
      }}
      className={`relative flex h-full min-h-0 flex-col overflow-hidden rounded-xl bg-[#0b0b0d] ${
        showPaneHeader
          ? active
            ? 'border border-white/[0.14]'
            : 'border border-white/[0.06] hover:border-white/[0.1]'
          : ''
      }`}
    >
      {/* Pane Header (only shown when multi-pane or hovered controls needed) */}
      {showPaneHeader && (
        <div className="relative flex h-9 shrink-0 items-center justify-between border-b border-white/[0.06] bg-[#141416] px-3 text-xs">
          <div className="flex min-w-0 items-center gap-2">
            <AntigravityArchLogo size={16} />
            <span className="truncate font-medium text-zinc-200">{pane.accountName}</span>
            <span className="truncate text-[11px] text-zinc-500">{pane.title || folderLabel}</span>
          </div>

          <div className="flex shrink-0 items-center gap-1 text-zinc-400">
            <button
              type="button"
              onClick={(e) => {
                e.stopPropagation();
                setMenuOpen((v) => !v);
              }}
              title="Optionen"
              className="rounded p-1 hover:bg-white/[0.06] hover:text-zinc-100"
            >
              <MoreHorizontal className="h-3.5 w-3.5" />
            </button>
            {canMaximize && (
              <button
                type="button"
                onClick={(e) => {
                  e.stopPropagation();
                  onToggleMaximize();
                }}
                title={maximized ? 'Wiederherstellen' : 'Maximieren'}
                className="rounded p-1 hover:bg-white/[0.06] hover:text-zinc-100"
              >
                {maximized ? <Minimize2 className="h-3.5 w-3.5" /> : <Maximize2 className="h-3.5 w-3.5" />}
              </button>
            )}
            <button
              type="button"
              onClick={(e) => {
                e.stopPropagation();
                onAddPane();
              }}
              title="Neuer Chat"
              className="rounded p-1 hover:bg-white/[0.06] hover:text-zinc-100"
            >
              <Plus className="h-3.5 w-3.5" />
            </button>
            <button
              type="button"
              onClick={(e) => {
                e.stopPropagation();
                onClose();
              }}
              title="Pane schliessen"
              className="rounded p-1 hover:bg-red-500/20 hover:text-red-300"
            >
              <X className="h-3.5 w-3.5" />
            </button>
          </div>
        </div>
      )}

      {menuOpen && (
        <div
          onClick={(e) => e.stopPropagation()}
          className="absolute top-10 right-3 z-30 w-56 rounded-xl border border-white/[0.1] bg-[#18181b] p-1.5 shadow-2xl"
        >
          <div className="px-2 py-1 text-[10px] font-semibold tracking-wider text-zinc-500 uppercase">
            Account wechseln
          </div>
          {accounts.map((acc) => (
            <button
              key={acc.id}
              type="button"
              onClick={() => {
                onUpdatePane({
                  accountId: acc.id,
                  accountName: acc.name,
                  conversationId: null,
                });
                setMenuOpen(false);
              }}
              className={`flex w-full items-center justify-between rounded-lg px-2 py-1.5 text-left text-xs ${
                acc.id === pane.accountId
                  ? 'bg-white/[0.08] text-white'
                  : 'text-zinc-300 hover:bg-white/[0.05]'
              }`}
            >
              <span className="truncate">{acc.name}</span>
              {acc.email && <span className="truncate text-[10px] text-zinc-500">{acc.email}</span>}
            </button>
          ))}
          <div className="my-1 border-t border-white/[0.06]" />
          <button
            type="button"
            onClick={() => {
              setMenuOpen(false);
              onOpenTerminal();
            }}
            className="flex w-full items-center gap-2 rounded-lg px-2 py-1.5 text-left text-xs text-zinc-300 hover:bg-white/[0.05]"
          >
            <TerminalIcon className="h-3.5 w-3.5 text-blue-400" />
            Als interaktives Terminal oeffnen
          </button>
        </div>
      )}

      {isEmpty ? (
        /* Antigravity Centered Welcome + Floating Composer */
        <div className="flex min-h-0 flex-1 flex-col items-center justify-between px-6 pt-16 pb-6">
          <div className="flex flex-1 flex-col items-center justify-center text-center">
            <AntigravityArchLogo size={64} />
            <h1 className="mt-5 text-[22px] font-normal tracking-tight text-zinc-100">
              Hey {greetingName}, what should we build today?
            </h1>
          </div>
          <div className="w-full shrink-0 pt-4">{composerCard}</div>
        </div>
      ) : (
        /* Active Conversation Transcript + Docked Bottom Composer */
        <>
          <div ref={scrollRef} className="min-h-0 flex-1 overflow-y-auto px-6 py-6">
            <div className="mx-auto max-w-[740px] space-y-6">
              {pane.turns.map((turn) => (
                <div key={turn.id} className="space-y-3.5">
                  {turn.prompt && (
                    <div className="flex justify-end">
                      <div className="max-w-[85%] rounded-2xl border border-white/[0.06] bg-[#18181b] px-4 py-2.5 text-[13.5px] leading-relaxed whitespace-pre-wrap break-words text-zinc-100">
                        {turn.prompt}
                      </div>
                    </div>
                  )}

                  <ReasoningBlock reasoning={turn.reasoning} active={turn.status === 'running'} />

                  {turn.tools.length > 0 && (
                    <div className="space-y-2.5 pl-0.5">
                      {turn.tools.map((tool) => (
                        <ToolStepView key={tool.id} tool={tool} />
                      ))}
                    </div>
                  )}

                  {turn.response && (
                    <div className="min-w-0 text-[13.5px] leading-relaxed text-zinc-200">
                      <MarkdownView content={turn.response} />
                    </div>
                  )}

                  {turn.error && (
                    <div className="rounded-xl border border-red-500/30 bg-red-500/10 px-3.5 py-2.5 text-xs text-red-300">
                      {turn.error}
                    </div>
                  )}

                  {turn.status === 'running' ? (
                    <div className="flex items-center gap-2 font-mono text-xs text-blue-400">
                      <span className="animate-spin">✦</span>
                      <span>Working...</span>
                      <span className="text-zinc-500">
                        (
                        <button
                          type="button"
                          onClick={onAbort}
                          className="underline decoration-zinc-600 hover:text-zinc-200"
                        >
                          esc to interrupt
                        </button>{' '}
                        · {elapsed}s · ↓ {formatTokens(turn.outputTokens + turn.thinkingTokens)} tokens)
                      </span>
                    </div>
                  ) : (
                    (turn.durationSecs > 0 || turn.outputTokens > 0) && (
                      <div className="font-mono text-[11px] text-zinc-500">
                        ✓ {turn.durationSecs.toFixed(1)}s · ↓ {formatTokens(turn.outputTokens)} out
                        {turn.thinkingTokens > 0 ? ` · ${formatTokens(turn.thinkingTokens)} think` : ''}
                        {turn.status === 'aborted' ? ' · abgebrochen' : ''}
                      </div>
                    )
                  )}
                </div>
              ))}

              {running && !runningTurn && (
                <div className="flex items-center gap-2 font-mono text-xs text-blue-400">
                  <span className="animate-spin">✦</span>
                  <span>Starting agy... ({elapsed}s)</span>
                </div>
              )}
            </div>
          </div>

          <div className="shrink-0 px-4 pt-1 pb-4">{composerCard}</div>
        </>
      )}
    </div>
  );
}
