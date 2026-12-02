import { getCurrentWindow } from '@tauri-apps/api/window';
import {
  ArrowLeft,
  ArrowRight,
  Bell,
  Briefcase,
  Check,
  Clock,
  Columns2,
  ExternalLink,
  Folder,
  FolderOpen,
  FolderPlus,
  LayoutGrid,
  ListFilter,
  LogOut,
  MessageSquare,
  Minus,
  MoreVertical,
  PanelLeft,
  PanelRight,
  Pencil,
  Plus,
  Search,
  Settings,
  Square,
  Terminal as TerminalIcon,
  Trash2,
  X,
} from 'lucide-react';
import { useCallback, useEffect, useMemo, useRef, useState } from 'react';
import { api } from './api';
import { AccountModal, type AccountModalState } from './components/AccountModal';
import { AntigravityArchLogo, ChatPane, type ChatPaneState } from './components/ChatPane';
import { RightPanel, type RightTab } from './components/RightPanel';
import { SettingsModal } from './components/SettingsModal';
import { TerminalPane, type TerminalBufferStore } from './components/TerminalPane';
import type {
  AccountInfo,
  AgyModelInfo,
  AppSettings,
  ChatToolStep,
  ChatTurn,
  ConversationSummary,
  DashboardState,
  GuiSessionInfo,
} from './types';

type CenterPane =
  | ChatPaneState
  | {
      paneId: string;
      kind: 'terminal';
      session: GuiSessionInfo;
    };

function makeId(): string {
  return globalThis.crypto?.randomUUID?.() ?? `p-${Date.now()}-${Math.random().toString(36).slice(2, 8)}`;
}

function isTauriRuntime(): boolean {
  return typeof window !== 'undefined' && '__TAURI_INTERNALS__' in window;
}

const FALLBACK_MODELS: AgyModelInfo[] = [
  { id: 'gemini-4-hydrogen-high', label: 'Gemini 4 Hydrogen (High)', group: 'Gemini' },
  { id: 'gemini-4-hydrogen-xhigh', label: 'Gemini 4 Hydrogen (XHigh)', group: 'Gemini' },
  { id: 'gemini-4-hydrogen-medium', label: 'Gemini 4 Hydrogen (Medium)', group: 'Gemini' },
  { id: 'gemini-4-hydrogen-low', label: 'Gemini 4 Hydrogen (Low)', group: 'Gemini' },
  { id: 'gemini-4-neon-high', label: 'Gemini 4 Neon (High)', group: 'Gemini' },
  { id: 'gemini-4-carbon-high', label: 'Gemini 4 Carbon (High)', group: 'Gemini' },
  { id: 'claude-opus-5-5-high', label: 'Claude Opus 5.5 (High)', group: 'Claude' },
  { id: 'claude-sonnet-5-5-high', label: 'Claude Sonnet 5.5 (High)', group: 'Claude' },
];

export default function App() {
  const [state, setState] = useState<DashboardState | null>(null);
  const [panes, setPanes] = useState<CenterPane[]>([]);
  const [activePaneId, setActivePaneId] = useState<string | null>(null);
  const [maximizedPaneId, setMaximizedPaneId] = useState<string | null>(null);
  const [sidebarOpen, setSidebarOpen] = useState(true);
  const [rightOpen, setRightOpen] = useState(false);
  const [rightTab, setRightTab] = useState<RightTab>('dashboard');
  const [expandedAccounts, setExpandedAccounts] = useState<Record<string, boolean>>({});
  const [modelsByAccount, setModelsByAccount] = useState<Record<string, AgyModelInfo[]>>({});
  const [modal, setModal] = useState<AccountModalState>(null);
  const [settingsOpen, setSettingsOpen] = useState(false);
  const [refreshingWeekly, setRefreshingWeekly] = useState(false);
  const [toast, setToast] = useState<{ text: string; error?: boolean } | null>(null);

  const buffersRef = useRef<Map<string, string>>(new Map());
  const listenersRef = useRef<Map<string, Set<(chunk: string) => void>>>(new Map());
  const stateRef = useRef<DashboardState | null>(null);
  stateRef.current = state;

  const bufferStore = useMemo<TerminalBufferStore>(
    () => ({
      get: (id) => buffersRef.current.get(id) ?? '',
      subscribe: (id, fn) => {
        let set = listenersRef.current.get(id);
        if (!set) {
          set = new Set();
          listenersRef.current.set(id, set);
        }
        set.add(fn);
        return () => {
          listenersRef.current.get(id)?.delete(fn);
        };
      },
    }),
    [],
  );

  const showToast = useCallback((text: string, error = false) => {
    setToast({ text, error });
  }, []);

  useEffect(() => {
    if (!toast) return;
    const t = setTimeout(() => setToast(null), 4200);
    return () => clearTimeout(t);
  }, [toast]);

  const loadModelsFor = useCallback(async (accountId: string) => {
    if (modelsByAccount[accountId]?.length) return;
    try {
      const list = await api.fetchModels(accountId);
      if (list.length > 0) {
        setModelsByAccount((prev) => ({ ...prev, [accountId]: list }));
      }
    } catch {
      // Keep fallback models
    }
  }, [modelsByAccount]);

  const loadState = useCallback(async () => {
    try {
      const next = await api.getState();
      setState(next);
      setExpandedAccounts((prev) => {
        if (Object.keys(prev).length > 0) return prev;
        const first = next.accounts.find((a) => !a.isMain) ?? next.accounts[0];
        return first ? { [first.id]: true } : {};
      });
      setPanes((prev) => {
        if (prev.length > 0) return prev;
        const firstAcc = next.accounts.find((a) => !a.isMain) ?? next.accounts[0];
        if (!firstAcc) return prev;
        const defaultCwd = next.settings.defaultCwd || next.paths.realHome;
        const paneId = makeId();
        setActivePaneId(paneId);
        return [
          {
            paneId,
            kind: 'chat',
            accountId: firstAcc.id,
            accountName: firstAcc.name,
            cwd: defaultCwd,
            title: 'Antigravity Chat',
            conversationId: null,
            model: next.settings.defaultModel || 'gemini-4-hydrogen-high',
            effort: next.settings.defaultEffort || 'high',
            mode: next.settings.defaultMode || 'accept-edits',
            turns: [],
            activeTurnId: null,
            startedTurnAt: null,
          },
        ];
      });
    } catch (err) {
      showToast(err instanceof Error ? err.message : String(err), true);
    }
  }, [showToast]);

  useEffect(() => {
    void loadState();
  }, [loadState]);

  useEffect(() => {
    if (!state) return;
    const first = state.accounts.find((a) => a.loggedIn) ?? state.accounts[0];
    if (first) {
      void loadModelsFor(first.id);
    }
  }, [state, loadModelsFor]);

  useEffect(() => {
    if (!state) return;
    if (state.accounts.some((a) => (a.loggedIn || a.isMain) && a.weekly.needsRefresh)) {
      void api.refreshWeekly(null, false).then((next) => setState(next)).catch(() => {});
    }
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [Boolean(state)]);

  useEffect(() => {
    let unsubData: (() => void) | undefined;
    let unsubExit: (() => void) | undefined;
    let unsubHeadless: (() => void) | undefined;

    void api.onPtyData(({ sessionId, data }) => {
      const prev = buffersRef.current.get(sessionId) ?? '';
      const combined = prev.length > 200_000 ? prev.slice(-150_000) + data : prev + data;
      buffersRef.current.set(sessionId, combined);
      listenersRef.current.get(sessionId)?.forEach((cb) => cb(data));
    }).then((fn) => {
      unsubData = fn;
    });

    void api.onPtyExit(({ sessionId, code }) => {
      setPanes((prev) =>
        prev.map((p) =>
          p.kind === 'terminal' && p.session.sessionId === sessionId
            ? { ...p, session: { ...p.session, running: false, exitCode: code } }
            : p,
        ),
      );
      void loadState();
    }).then((fn) => {
      unsubExit = fn;
    });

    void api.onHeadlessEvent(({ paneId, turnId, event }) => {
      const evType = String(event.type || '');
      setPanes((prev) =>
        prev.map((p) => {
          if (p.kind !== 'chat' || p.paneId !== paneId) return p;

          if (evType === 'init') {
            const cid = typeof event.conversationId === 'string' ? event.conversationId : null;
            return cid ? { ...p, conversationId: cid } : p;
          }

          if (evType === 'turn_finished') {
            const cid = typeof event.conversationId === 'string' ? event.conversationId : p.conversationId;
            const finishedTurn = event.turn as ChatTurn | undefined;
            const nextTurns = finishedTurn
              ? p.turns.map((t) => (t.id === turnId ? finishedTurn : t))
              : p.turns;
            return {
              ...p,
              conversationId: cid,
              turns: nextTurns,
              activeTurnId: p.activeTurnId === turnId ? null : p.activeTurnId,
              startedTurnAt: p.activeTurnId === turnId ? null : p.startedTurnAt,
            };
          }

          const nextTurns = p.turns.map((turn) => {
            if (turn.id !== turnId) return turn;
            if (evType === 'text') {
              return { ...turn, response: turn.response + String(event.text || '') };
            }
            if (evType === 'reasoning') {
              return { ...turn, reasoning: turn.reasoning + String(event.text || '') };
            }
            if (evType === 'usage') {
              return {
                ...turn,
                inputTokens: Number(event.inputTokens ?? turn.inputTokens),
                outputTokens: Number(event.outputTokens ?? turn.outputTokens),
                thinkingTokens: Number(event.thinkingTokens ?? turn.thinkingTokens),
              };
            }
            if (evType === 'tool_start') {
              const tool = event.tool as ChatToolStep;
              const exists = turn.tools.some((t) => t.id === tool.id);
              return {
                ...turn,
                tools: exists
                  ? turn.tools.map((t) => (t.id === tool.id ? tool : t))
                  : [...turn.tools, tool],
              };
            }
            if (evType === 'tool_done') {
              const tid = String(event.id || '');
              return {
                ...turn,
                tools: turn.tools.map((t) =>
                  t.id === tid
                    ? {
                        ...t,
                        status: String(event.status || 'done'),
                        output: String(event.output || ''),
                      }
                    : t,
                ),
              };
            }
            if (evType === 'error') {
              return { ...turn, error: String(event.message || 'Fehler') };
            }
            return turn;
          });
          return { ...p, turns: nextTurns };
        }),
      );
      if (evType === 'turn_finished') {
        void loadState();
      }
    }).then((fn) => {
      unsubHeadless = fn;
    });

    return () => {
      unsubData?.();
      unsubExit?.();
      unsubHeadless?.();
    };
  }, [loadState]);

  const openChatPane = useCallback(
    (accountId: string, customCwd?: string) => {
      const st = stateRef.current;
      const acc = st?.accounts.find((a) => a.id === accountId);
      const paneId = makeId();
      const pane: ChatPaneState = {
        paneId,
        kind: 'chat',
        accountId,
        accountName: acc?.name ?? accountId,
        cwd: customCwd || st?.settings.defaultCwd || st?.paths.realHome || '.',
        title: 'Neuer Chat',
        conversationId: null,
        model: st?.settings.defaultModel || 'gemini-4-hydrogen-high',
        effort: st?.settings.defaultEffort || 'high',
        mode: st?.settings.defaultMode || 'accept-edits',
        turns: [],
        activeTurnId: null,
        startedTurnAt: null,
      };
      setPanes((prev) => [...prev, pane]);
      setActivePaneId(paneId);
      setMaximizedPaneId(null);
      void loadModelsFor(accountId);
    },
    [loadModelsFor],
  );

  const openTerminalPane = useCallback(
    async (accountId: string, customCwd?: string) => {
      const st = stateRef.current;
      try {
        const sess = await api.startPtySession({
          accountId,
          cwd: customCwd || st?.settings.defaultCwd || st?.paths.realHome,
        });
        const paneId = `term-${sess.sessionId}`;
        setPanes((prev) => [...prev, { paneId, kind: 'terminal', session: sess }]);
        setActivePaneId(paneId);
        setMaximizedPaneId(null);
      } catch (err) {
        showToast(err instanceof Error ? err.message : String(err), true);
      }
    },
    [showToast],
  );

  const openGridTerminals = async () => {
    const st = stateRef.current;
    if (!st) return;
    const savedIds = st.accounts.filter((a) => !a.isMain).map((a) => a.id);
    if (savedIds.length === 0) {
      showToast('Noch keine Accounts hinterlegt.', true);
      return;
    }
    try {
      const created = await api.startPtyGrid({
        accountIds: savedIds,
        cwd: st.settings.defaultCwd || st.paths.realHome,
      });
      const termPanes: CenterPane[] = created.map((sess) => ({
        paneId: `term-${sess.sessionId}`,
        kind: 'terminal',
        session: sess,
      }));
      setPanes(termPanes);
      if (termPanes[0]) setActivePaneId(termPanes[0].paneId);
      setMaximizedPaneId(null);
    } catch (err) {
      showToast(err instanceof Error ? err.message : String(err), true);
    }
  };

  const openConversation = async (conv: ConversationSummary) => {
    const existing = panes.find(
      (p) => p.kind === 'chat' && p.conversationId === conv.conversationId && p.accountId === conv.accountId,
    );
    if (existing) {
      setActivePaneId(existing.paneId);
      setMaximizedPaneId(null);
      return;
    }

    try {
      const detail = await api.loadConversation(conv.accountId, conv.conversationId);
      const st = stateRef.current;
      const paneId = makeId();
      const pane: ChatPaneState = {
        paneId,
        kind: 'chat',
        accountId: detail.accountId,
        accountName: detail.accountName,
        cwd: detail.cwd || st?.settings.defaultCwd || st?.paths.realHome || '.',
        title: detail.title,
        conversationId: detail.conversationId,
        model: detail.model || st?.settings.defaultModel || 'gemini-4-hydrogen-high',
        effort: detail.effort || st?.settings.defaultEffort || 'high',
        mode: detail.mode || st?.settings.defaultMode || 'accept-edits',
        turns: detail.turns,
        activeTurnId: null,
        startedTurnAt: null,
      };
      setPanes((prev) => [...prev, pane]);
      setActivePaneId(paneId);
      setMaximizedPaneId(null);
      void loadModelsFor(detail.accountId);
    } catch (err) {
      showToast(err instanceof Error ? err.message : String(err), true);
    }
  };

  const sendHeadlessPrompt = async (paneId: string, prompt: string) => {
    const pane = panes.find((p): p is ChatPaneState => p.kind === 'chat' && p.paneId === paneId);
    if (!pane || pane.activeTurnId) return;

    const priorTurns = pane.turns;
    try {
      const turnId = await api.startHeadlessTurn({
        paneId,
        accountId: pane.accountId,
        cwd: pane.cwd,
        prompt,
        model: pane.model,
        effort: pane.effort,
        mode: pane.mode,
        conversationId: pane.conversationId,
        existingTurns: priorTurns,
      });

      const optimisticTurn: ChatTurn = {
        id: turnId,
        prompt,
        reasoning: '',
        response: '',
        tools: [],
        status: 'running',
        error: null,
        model: pane.model,
        effort: pane.effort,
        mode: pane.mode,
        durationSecs: 0,
        inputTokens: 0,
        outputTokens: 0,
        thinkingTokens: 0,
        createdAt: Date.now(),
      };

      const nextTitle = pane.turns.length === 0 ? prompt.slice(0, 48) : pane.title;
      setPanes((prev) =>
        prev.map((p) =>
          p.kind === 'chat' && p.paneId === paneId
            ? {
                ...p,
                title: nextTitle,
                turns: [...p.turns, optimisticTurn],
                activeTurnId: turnId,
                startedTurnAt: Date.now(),
              }
            : p,
        ),
      );
    } catch (err) {
      showToast(err instanceof Error ? err.message : String(err), true);
    }
  };

  const abortHeadlessTurn = async (paneId: string) => {
    const pane = panes.find((p): p is ChatPaneState => p.kind === 'chat' && p.paneId === paneId);
    if (!pane?.activeTurnId) return;
    await api.abortHeadlessTurn(pane.activeTurnId);
  };

  const closePane = async (pane: CenterPane) => {
    if (pane.kind === 'terminal') {
      await api.ptyKill(pane.session.sessionId);
      buffersRef.current.delete(pane.session.sessionId);
      listenersRef.current.delete(pane.session.sessionId);
    } else if (pane.activeTurnId) {
      await api.abortHeadlessTurn(pane.activeTurnId);
    }
    setPanes((prev) => prev.filter((p) => p.paneId !== pane.paneId));
    if (maximizedPaneId === pane.paneId) setMaximizedPaneId(null);
  };

  const handleRefreshWeekly = async () => {
    setRefreshingWeekly(true);
    try {
      const next = await api.refreshWeekly(null, true);
      setState(next);
      showToast('Weekly-Limits aktualisiert.');
    } catch (err) {
      showToast(err instanceof Error ? err.message : String(err), true);
    } finally {
      setRefreshingWeekly(false);
    }
  };

  const displayUsername =
    state?.settings.username.trim() ||
    state?.accounts.find((a) => !a.isMain)?.name ||
    'CodeForge';
  const activeChatCount = panes.filter((p) => p.kind === 'chat' && p.activeTurnId).length;
  const visiblePanes = maximizedPaneId
    ? panes.filter((p) => p.paneId === maximizedPaneId)
    : panes;

  const paneLayoutClass =
    maximizedPaneId || visiblePanes.length <= 1
      ? 'grid-cols-1'
      : visiblePanes.length === 2
        ? 'grid-cols-1'
        : 'grid-cols-2';

  const activeAccountModels = useMemo(() => {
    const activePane = panes.find((p) => p.paneId === activePaneId);
    const accId = activePane?.kind === 'chat' ? activePane.accountId : state?.accounts[0]?.id ?? '-';
    return modelsByAccount[accId] ?? FALLBACK_MODELS;
  }, [panes, activePaneId, modelsByAccount, state]);

  const primaryAccountId =
    state?.accounts.find((a) => !a.isMain)?.id ?? state?.accounts[0]?.id ?? '-';

  return (
    <div className="flex h-screen w-screen flex-col overflow-hidden bg-[#0b0b0d] text-zinc-100 select-none">
      {/* Top Window Chrome Bar matching Antigravity */}
      <header className="shrink-0 bg-[#141416]">
        {/* Top menu bar */}
        <div className="flex h-7 items-center justify-between px-3 text-[11.5px] text-zinc-400">
          <div className="flex items-center gap-3.5">
            <button
              type="button"
              onClick={() => setSettingsOpen(true)}
              className="hover:text-zinc-100"
            >
              Antigravity
            </button>
            <button
              type="button"
              onClick={() => openChatPane(primaryAccountId)}
              className="hover:text-zinc-100"
            >
              Workspace
            </button>
            <button
              type="button"
              onClick={() => setRightOpen((v) => !v)}
              className="hover:text-zinc-100"
            >
              View
            </button>
            <button
              type="button"
              onClick={() => void openGridTerminals()}
              className="hover:text-zinc-100"
            >
              Window
            </button>
          </div>

          <div data-tauri-drag-region className="h-full flex-1" />

          {/* Window controls */}
          <div className="flex items-center gap-1.5">
            <button
              type="button"
              onClick={() => isTauriRuntime() && void getCurrentWindow().minimize()}
              title="Minimieren"
              className="flex h-5 w-5 items-center justify-center rounded-full text-zinc-400 hover:bg-white/[0.08] hover:text-zinc-100"
            >
              <Minus className="h-3 w-3" />
            </button>
            <button
              type="button"
              onClick={() => isTauriRuntime() && void getCurrentWindow().toggleMaximize()}
              title="Maximieren"
              className="flex h-5 w-5 items-center justify-center rounded-full text-zinc-400 hover:bg-white/[0.08] hover:text-zinc-100"
            >
              <Square className="h-2.5 w-2.5" />
            </button>
            <button
              type="button"
              onClick={() => isTauriRuntime() && void getCurrentWindow().close()}
              title="Schliessen"
              className="flex h-5 w-5 items-center justify-center rounded-full text-zinc-400 hover:bg-red-500/20 hover:text-red-300"
            >
              <X className="h-3 w-3" />
            </button>
          </div>
        </div>

        {/* Navigation & Toolbar Row */}
        <div className="flex h-8 items-center justify-between border-b border-white/[0.06] px-2.5">
          <div className="flex items-center gap-1 text-zinc-400">
            <div className="mr-1.5 flex items-center justify-center px-1">
              <AntigravityArchLogo size={16} />
            </div>
            <button
              type="button"
              onClick={() => setSidebarOpen((v) => !v)}
              title="Sidebar ein/ausblenden"
              className="rounded-md p-1 transition-colors hover:bg-white/[0.06] hover:text-zinc-100"
            >
              <PanelLeft className="h-3.5 w-3.5" />
            </button>
            <button
              type="button"
              onClick={() => void openGridTerminals()}
              title="Terminal-Grid"
              className="rounded-md p-1 transition-colors hover:bg-white/[0.06] hover:text-zinc-100"
            >
              <Columns2 className="h-3.5 w-3.5" />
            </button>
            <button
              type="button"
              onClick={() => {
                const idx = panes.findIndex((p) => p.paneId === activePaneId);
                if (idx > 0) setActivePaneId(panes[idx - 1].paneId);
              }}
              title="Vorheriger Tab"
              className="rounded-md p-1 transition-colors hover:bg-white/[0.06] hover:text-zinc-100"
            >
              <ArrowLeft className="h-3.5 w-3.5" />
            </button>
            <button
              type="button"
              onClick={() => {
                const idx = panes.findIndex((p) => p.paneId === activePaneId);
                if (idx >= 0 && idx < panes.length - 1) setActivePaneId(panes[idx + 1].paneId);
              }}
              title="Naechster Tab"
              className="rounded-md p-1 transition-colors hover:bg-white/[0.06] hover:text-zinc-100"
            >
              <ArrowRight className="h-3.5 w-3.5" />
            </button>
            <button
              type="button"
              onClick={() => {
                setRightOpen(true);
                setRightTab('history');
              }}
              title="Verlauf durchsuchen"
              className="rounded-md p-1 transition-colors hover:bg-white/[0.06] hover:text-zinc-100"
            >
              <Search className="h-3.5 w-3.5" />
            </button>
          </div>

          <div data-tauri-drag-region className="h-full flex-1" />

          <div className="flex items-center gap-1 text-zinc-400">
            <button
              type="button"
              onClick={() => {
                setRightOpen(true);
                setRightTab('sessions');
              }}
              title="Aktive Sessions"
              className="relative rounded-md p-1 transition-colors hover:bg-white/[0.06] hover:text-zinc-100"
            >
              <Bell className="h-3.5 w-3.5" />
              {(activeChatCount > 0 ||
                (state?.guiSessions.length ?? 0) > 0 ||
                (state?.externalSessions.length ?? 0) > 0) && (
                <span className="absolute top-1 right-1 h-1.5 w-1.5 rounded-full bg-[#3b82f6]" />
              )}
            </button>
            <button
              type="button"
              onClick={() => setRightOpen((v) => !v)}
              title="Dashboard & Verlauf"
              className={`rounded-md p-1 transition-colors ${
                rightOpen
                  ? 'bg-white/[0.08] text-zinc-100'
                  : 'hover:bg-white/[0.06] hover:text-zinc-100'
              }`}
            >
              <PanelRight className="h-3.5 w-3.5" />
            </button>
            <button
              type="button"
              onClick={() => setSettingsOpen(true)}
              title="Einstellungen"
              className="rounded-md p-1 transition-colors hover:bg-white/[0.06] hover:text-zinc-100"
            >
              <MoreVertical className="h-3.5 w-3.5" />
            </button>
          </div>
        </div>
      </header>

      {/* Main Body */}
      <div className="flex min-h-0 flex-1 overflow-hidden">
        {/* Left Sidebar matching Antigravity */}
        {sidebarOpen && (
          <aside className="flex w-[248px] shrink-0 flex-col border-r border-white/[0.06] bg-[#141416]">
            {/* Top Primary Actions */}
            <div className="space-y-1 px-2.5 pt-2.5 pb-2">
              <button
                type="button"
                onClick={() => openChatPane(primaryAccountId)}
                className="flex w-full items-center gap-2 rounded-lg border border-white/[0.07] bg-[#232327] px-3 py-1.5 text-left text-[12.5px] font-medium text-zinc-100 transition-colors hover:bg-[#2a2a2f]"
              >
                <Plus className="h-3.5 w-3.5 text-zinc-300" />
                <span>New Conversation</span>
              </button>

              <button
                type="button"
                onClick={() => {
                  setRightOpen(true);
                  setRightTab('sessions');
                }}
                className="flex w-full items-center gap-2.5 rounded-lg px-2.5 py-1.5 text-left text-[12.5px] text-zinc-400 transition-colors hover:bg-white/[0.05] hover:text-zinc-100"
              >
                <Clock className="h-3.5 w-3.5 text-zinc-500" />
                <span>Automations</span>
              </button>

              <button
                type="button"
                onClick={() => {
                  setRightOpen(true);
                  setRightTab('dashboard');
                }}
                className="flex w-full items-center gap-2.5 rounded-lg px-2.5 py-1.5 text-left text-[12.5px] text-zinc-400 transition-colors hover:bg-white/[0.05] hover:text-zinc-100"
              >
                <Briefcase className="h-3.5 w-3.5 text-zinc-500" />
                <span>Customizations</span>
              </button>
            </div>

            {/* Projects / Accounts Section */}
            <div className="flex items-center justify-between px-3.5 pt-3 pb-1.5">
              <span className="text-[11px] font-medium text-zinc-500">Projects</span>
              <div className="flex items-center gap-1 text-zinc-500">
                <button
                  type="button"
                  onClick={() => {
                    setRightOpen(true);
                    setRightTab('dashboard');
                  }}
                  title="Limits & Uebersicht"
                  className="rounded p-0.5 hover:bg-white/[0.06] hover:text-zinc-200"
                >
                  <ListFilter className="h-3.5 w-3.5" />
                </button>
                <button
                  type="button"
                  onClick={() => setModal({ kind: 'add' })}
                  title="Neuen Account / Projekt anlegen"
                  className="rounded p-0.5 hover:bg-white/[0.06] hover:text-zinc-200"
                >
                  <FolderPlus className="h-3.5 w-3.5" />
                </button>
              </div>
            </div>

            <div className="flex-1 space-y-2 overflow-y-auto px-2 pb-3">
              {state?.accounts.map((acc) => {
                const isExpanded = expandedAccounts[acc.id] ?? true;
                const accConvs = state.conversations.filter((c) => c.accountId === acc.id);
                const hasActive = panes.some(
                  (p) =>
                    (p.kind === 'chat' && p.accountId === acc.id) ||
                    (p.kind === 'terminal' && p.session.accountId === acc.id),
                );

                return (
                  <AccountTreeItem
                    key={acc.id}
                    account={acc}
                    expanded={isExpanded}
                    conversations={accConvs}
                    hasActivePane={hasActive}
                    onToggle={() => {
                      setExpandedAccounts((prev) => ({ ...prev, [acc.id]: !isExpanded }));
                      void loadModelsFor(acc.id);
                    }}
                    onStartChat={() => openChatPane(acc.id)}
                    onStartTerminal={() => void openTerminalPane(acc.id)}
                    onStartExternal={() =>
                      void api
                        .startExternalAccount(
                          acc.id,
                          state.settings.defaultCwd || state.paths.realHome,
                        )
                        .then((m) => showToast(m))
                        .catch((e) => showToast(String(e), true))
                    }
                    onOpenConversation={(c) => void openConversation(c)}
                    onRename={() => setModal({ kind: 'rename', account: acc })}
                    onLogout={() => setModal({ kind: 'logout', account: acc })}
                    onDelete={() => setModal({ kind: 'delete', account: acc })}
                  />
                );
              })}

              {state && state.accounts.filter((a) => !a.isMain).length === 0 && (
                <button
                  type="button"
                  onClick={() => setModal({ kind: 'add' })}
                  className="mt-2 w-full rounded-lg border border-dashed border-white/[0.08] p-2.5 text-center text-[11.5px] text-zinc-400 hover:border-white/[0.16] hover:text-zinc-200"
                >
                  + Add Account
                </button>
              )}
            </div>

            {/* Bottom Settings Footer */}
            <div className="shrink-0 border-t border-white/[0.06] px-2.5 py-2">
              <button
                type="button"
                onClick={() => setSettingsOpen(true)}
                className="flex w-full items-center gap-2.5 rounded-lg px-2.5 py-1.5 text-left text-[12.5px] text-zinc-400 transition-colors hover:bg-white/[0.05] hover:text-zinc-100"
              >
                <Settings className="h-3.5 w-3.5 text-zinc-500" />
                <span>Settings</span>
              </button>
            </div>
          </aside>
        )}

        {/* Center + Optional Right Split Workspace */}
        <main className="relative flex min-w-0 flex-1 gap-2 bg-[#0b0b0d]">
          {/* Center Multi-Pane Area */}
          <div className="min-w-0 flex-1">
            {visiblePanes.length === 0 ? (
              <div className="flex h-full flex-col items-center justify-center bg-[#0b0b0d] p-8 text-center">
                <div className="max-w-md space-y-4">
                  <AntigravityArchLogo size={56} className="mx-auto" />
                  <h2 className="text-[19px] font-normal text-zinc-100">
                    Hey {displayUsername}, what should we build today?
                  </h2>
                  <div className="flex flex-wrap justify-center gap-2 pt-2">
                    <button
                      type="button"
                      onClick={() => openChatPane(primaryAccountId)}
                      className="inline-flex items-center gap-1.5 rounded-lg bg-[#3b82f6] px-4 py-2 text-xs font-medium text-white hover:bg-[#2563eb]"
                    >
                      <MessageSquare className="h-3.5 w-3.5" />
                      New Conversation
                    </button>
                    <button
                      type="button"
                      onClick={() => void openGridTerminals()}
                      className="inline-flex items-center gap-1.5 rounded-lg border border-white/[0.08] bg-[#18181b] px-4 py-2 text-xs font-medium text-zinc-200 hover:bg-[#222226]"
                    >
                      <LayoutGrid className="h-3.5 w-3.5" />
                      Terminal Grid
                    </button>
                  </div>
                </div>
              </div>
            ) : (
              <div
                className={`grid h-full ${visiblePanes.length > 1 ? 'gap-2 p-2' : ''} ${paneLayoutClass}`}
                style={{ gridAutoRows: 'minmax(0, 1fr)' }}
              >
                {visiblePanes.map((pane) =>
                  pane.kind === 'chat' ? (
                    <ChatPane
                      key={pane.paneId}
                      pane={pane}
                      username={displayUsername}
                      accounts={state?.accounts ?? []}
                      models={modelsByAccount[pane.accountId] ?? FALLBACK_MODELS}
                      active={pane.paneId === activePaneId}
                      maximized={maximizedPaneId === pane.paneId}
                      canMaximize={panes.length > 1}
                      showPaneHeader={visiblePanes.length > 1}
                      onFocus={() => setActivePaneId(pane.paneId)}
                      onSend={(prompt) => void sendHeadlessPrompt(pane.paneId, prompt)}
                      onAbort={() => void abortHeadlessTurn(pane.paneId)}
                      onUpdatePane={(patch) => {
                        setPanes((prev) =>
                          prev.map((p) =>
                            p.paneId === pane.paneId && p.kind === 'chat' ? { ...p, ...patch } : p,
                          ),
                        );
                        if (patch.accountId) void loadModelsFor(patch.accountId);
                      }}
                      onAddPane={() => openChatPane(pane.accountId, pane.cwd)}
                      onToggleMaximize={() =>
                        setMaximizedPaneId((prev) => (prev === pane.paneId ? null : pane.paneId))
                      }
                      onClose={() => void closePane(pane)}
                      onOpenTerminal={() => void openTerminalPane(pane.accountId, pane.cwd)}
                    />
                  ) : (
                    <TerminalPane
                      key={pane.paneId}
                      session={pane.session}
                      bufferStore={bufferStore}
                      active={pane.paneId === activePaneId}
                      canMaximize={panes.length > 1}
                      maximized={maximizedPaneId === pane.paneId}
                      onFocus={() => setActivePaneId(pane.paneId)}
                      onToggleMaximize={() =>
                        setMaximizedPaneId((prev) => (prev === pane.paneId ? null : pane.paneId))
                      }
                      onClose={() => void closePane(pane)}
                      onRestart={() => {
                        const accId = pane.session.accountId;
                        const dir = pane.session.cwd;
                        void closePane(pane).then(() => openTerminalPane(accId, dir));
                      }}
                    />
                  ),
                )}
              </div>
            )}
          </div>

          {/* Right Dashboard / History / Sessions Panel */}
          {rightOpen && state && (
            <div className="py-2 pr-2">
              <RightPanel
                tab={rightTab}
                onChangeTab={setRightTab}
                onClose={() => setRightOpen(false)}
                accounts={state.accounts}
                agy={state.agy}
                conversations={state.conversations}
                guiSessions={state.guiSessions}
                externalSessions={state.externalSessions}
                activeChatsCount={activeChatCount}
                refreshingWeekly={refreshingWeekly}
                onRefreshWeekly={() => void handleRefreshWeekly()}
                onNewChat={(accId) => openChatPane(accId)}
                onNewTerminal={(accId) => void openTerminalPane(accId)}
                onStartExternal={(accId) =>
                  void api
                    .startExternalAccount(accId, state.settings.defaultCwd || state.paths.realHome)
                    .then((m) => showToast(m))
                    .catch((e) => showToast(String(e), true))
                }
                onStartExternalGrid={() =>
                  void api
                    .startExternalGrid(state.settings.defaultCwd || state.paths.realHome)
                    .then((m) => showToast(m))
                    .catch((e) => showToast(String(e), true))
                }
                onOpenConversation={(c) => void openConversation(c)}
                onDeleteConversation={(c) =>
                  void api
                    .deleteConversation(c.accountId, c.conversationId)
                    .then(() => loadState())
                    .catch((e) => showToast(String(e), true))
                }
                onFocusPty={(sid) => setActivePaneId(`term-${sid}`)}
                onKillPty={(sid) => {
                  const target = panes.find(
                    (p) => p.kind === 'terminal' && p.session.sessionId === sid,
                  );
                  if (target) {
                    void closePane(target);
                  } else {
                    void api.ptyKill(sid).then(() => loadState());
                  }
                }}
                onKillExternal={(name) =>
                  void api
                    .killExternalSession(name)
                    .then(() => loadState())
                    .catch((e) => showToast(String(e), true))
                }
              />
            </div>
          )}

          {toast && (
            <div
              className={`fixed right-4 bottom-4 z-50 flex items-center gap-2 rounded-xl border px-3.5 py-2 text-xs font-medium shadow-2xl ${
                toast.error
                  ? 'border-red-500/40 bg-red-950/95 text-red-200'
                  : 'border-white/[0.1] bg-[#18181b] text-zinc-100'
              }`}
            >
              {!toast.error && <Check className="h-3.5 w-3.5 text-emerald-400" />}
              {toast.text}
            </div>
          )}
        </main>
      </div>

      <AccountModal
        key={modal ? `${modal.kind}-${'account' in modal ? modal.account.id : 'new'}` : 'closed'}
        modal={modal}
        onClose={() => setModal(null)}
        onAdd={async (name, startNow) => {
          const created = await api.createAccount(name);
          await loadState();
          setExpandedAccounts((prev) => ({ ...prev, [created.id]: true }));
          showToast(`Account "${created.name}" angelegt.`);
          if (startNow) {
            await openTerminalPane(created.id);
          }
        }}
        onRename={async (id, name) => {
          await api.renameAccount(id, name);
          await loadState();
          showToast('Account umbenannt.');
        }}
        onLogout={async (id) => {
          await api.logoutAccount(id);
          await loadState();
          showToast('Account abgemeldet.');
        }}
        onDelete={async (id) => {
          await api.deleteAccount(id);
          await loadState();
          showToast('Account geloescht.');
        }}
      />

      {state && (
        <SettingsModal
          key={settingsOpen ? 'open' : 'closed'}
          openModal={settingsOpen}
          settings={state.settings}
          agy={state.agy}
          accounts={state.accounts}
          models={activeAccountModels}
          paths={state.paths}
          refreshingWeekly={refreshingWeekly}
          onRefreshWeekly={() => void handleRefreshWeekly()}
          onClose={() => setSettingsOpen(false)}
          onSave={async (next: AppSettings) => {
            const updated = await api.saveSettings(next);
            setState(updated);
            showToast('Einstellungen gespeichert.');
          }}
        />
      )}
    </div>
  );
}

function formatRelShort(ts: number): string {
  if (!ts) return '';
  const diffSec = Math.max(0, Math.floor((Date.now() - ts) / 1000));
  if (diffSec < 60) return `${diffSec}s`;
  const mins = Math.floor(diffSec / 60);
  if (mins < 60) return `${mins}m`;
  const hrs = Math.floor(mins / 60);
  if (hrs < 24) return `${hrs}h`;
  return `${Math.floor(hrs / 24)}d`;
}

interface AccountTreeItemProps {
  account: AccountInfo;
  expanded: boolean;
  conversations: ConversationSummary[];
  hasActivePane: boolean;
  onToggle: () => void;
  onStartChat: () => void;
  onStartTerminal: () => void;
  onStartExternal: () => void;
  onOpenConversation: (conv: ConversationSummary) => void;
  onRename: () => void;
  onLogout: () => void;
  onDelete: () => void;
}

function AccountTreeItem({
  account,
  expanded,
  conversations,
  hasActivePane,
  onToggle,
  onStartChat,
  onStartTerminal,
  onStartExternal,
  onOpenConversation,
  onRename,
  onLogout,
  onDelete,
}: AccountTreeItemProps) {
  const [showAll, setShowAll] = useState(false);
  const visibleConvs = showAll ? conversations : conversations.slice(0, 5);

  return (
    <div className="space-y-0.5">
      <div className="group flex items-center justify-between rounded-lg px-2 py-1 hover:bg-white/[0.04]">
        <button
          type="button"
          onClick={onToggle}
          className="flex min-w-0 flex-1 items-center gap-2 text-left text-[12.5px] font-medium text-zinc-300 group-hover:text-zinc-100"
        >
          {expanded ? (
            <FolderOpen className="h-3.5 w-3.5 shrink-0 text-zinc-500" />
          ) : (
            <Folder className="h-3.5 w-3.5 shrink-0 text-zinc-500" />
          )}
          <span className="truncate">{account.name}</span>
          {hasActivePane && <span className="h-1.5 w-1.5 shrink-0 rounded-full bg-[#3b82f6]" />}
        </button>

        <div className="flex shrink-0 items-center gap-0.5 opacity-0 transition-opacity group-hover:opacity-100">
          <button
            type="button"
            onClick={onStartChat}
            title="Neuer Chat"
            className="rounded p-1 text-zinc-400 hover:bg-white/[0.08] hover:text-zinc-100"
          >
            <Plus className="h-3 w-3" />
          </button>
          <button
            type="button"
            onClick={onStartTerminal}
            title="Terminal (PTY)"
            className="rounded p-1 text-zinc-400 hover:bg-white/[0.08] hover:text-zinc-100"
          >
            <TerminalIcon className="h-3 w-3" />
          </button>
          <button
            type="button"
            onClick={onStartExternal}
            title="Extern starten"
            className="rounded p-1 text-zinc-400 hover:bg-white/[0.08] hover:text-zinc-100"
          >
            <ExternalLink className="h-3 w-3" />
          </button>
          {!account.isMain && (
            <>
              <button
                type="button"
                onClick={onRename}
                title="Umbenennen"
                className="rounded p-1 text-zinc-400 hover:bg-white/[0.08] hover:text-zinc-100"
              >
                <Pencil className="h-3 w-3" />
              </button>
              <button
                type="button"
                onClick={onLogout}
                title="Abmelden"
                className="rounded p-1 text-zinc-400 hover:bg-white/[0.08] hover:text-amber-300"
              >
                <LogOut className="h-3 w-3" />
              </button>
              <button
                type="button"
                onClick={onDelete}
                title="Loeschen"
                className="rounded p-1 text-zinc-400 hover:bg-red-500/15 hover:text-red-300"
              >
                <Trash2 className="h-3 w-3" />
              </button>
            </>
          )}
        </div>
      </div>

      {expanded && (
        <div className="space-y-0.5 pl-4">
          {visibleConvs.map((conv, idx) => (
            <button
              key={conv.conversationId}
              type="button"
              onClick={() => onOpenConversation(conv)}
              title={conv.title}
              className="flex w-full items-center justify-between gap-2 rounded-md px-2 py-1 text-left text-[12px] text-zinc-400 transition-colors hover:bg-white/[0.05] hover:text-zinc-100"
            >
              <span className="truncate">{conv.title}</span>
              <span className="flex shrink-0 items-center gap-1.5 text-[11px] text-zinc-500">
                <span>{formatRelShort(conv.updatedAt)}</span>
                {idx < 2 && <span className="h-1.5 w-1.5 rounded-full bg-[#3b82f6]" />}
              </span>
            </button>
          ))}

          {conversations.length > 5 && (
            <button
              type="button"
              onClick={() => setShowAll((v) => !v)}
              className="px-2 py-0.5 text-[11px] text-zinc-500 hover:text-zinc-300"
            >
              {showAll ? 'Show less' : `See all (${conversations.length})`}
            </button>
          )}
        </div>
      )}
    </div>
  );
}
