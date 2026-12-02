import { open } from '@tauri-apps/plugin-dialog';
import { Briefcase, RefreshCw, Wrench, X } from 'lucide-react';
import { useState, type FormEvent } from 'react';
import type { AccountInfo, AgyDiscovery, AgyModelInfo, AppSettings, PathsInfo } from '../types';

type SettingsSection = 'general' | 'models' | 'accounts' | 'application';

interface SettingsModalProps {
  openModal: boolean;
  settings: AppSettings;
  agy: AgyDiscovery;
  accounts: AccountInfo[];
  models: AgyModelInfo[];
  paths: PathsInfo;
  refreshingWeekly: boolean;
  onRefreshWeekly: () => void;
  onClose: () => void;
  onSave: (next: AppSettings) => Promise<void>;
}

export function SettingsModal({
  openModal,
  settings,
  agy,
  accounts,
  models,
  paths,
  refreshingWeekly,
  onRefreshWeekly,
  onClose,
  onSave,
}: SettingsModalProps) {
  const [form, setForm] = useState<AppSettings>(settings);
  const [section, setSection] = useState<SettingsSection>('general');
  const [layoutChoice, setLayoutChoice] = useState<'knowledge' | 'engineering'>('engineering');
  const [busy, setBusy] = useState(false);

  if (!openModal) return null;

  const pickFolder = async () => {
    const selected = await open({ directory: true, multiple: false });
    if (typeof selected === 'string') {
      setForm((prev) => ({ ...prev, defaultCwd: selected }));
    }
  };

  const pickAgyFile = async () => {
    const selected = await open({ directory: false, multiple: false });
    if (typeof selected === 'string') {
      setForm((prev) => ({ ...prev, agyPath: selected }));
    }
  };

  const handleSubmit = async (e: FormEvent) => {
    e.preventDefault();
    setBusy(true);
    try {
      await onSave(form);
      onClose();
    } finally {
      setBusy(false);
    }
  };

  const displayName = form.username.trim() || accounts.find((a) => !a.isMain)?.name || 'User';
  const primaryEmail = accounts.find((a) => a.email)?.email || `${accounts.length} account(s)`;
  const avatarLetter = displayName.slice(0, 1).toUpperCase();

  const navItems: { id: SettingsSection; label: string }[] = [
    { id: 'general', label: 'General' },
    { id: 'application', label: 'Application' },
    { id: 'models', label: 'Models' },
    { id: 'accounts', label: 'Accounts' },
  ];

  return (
    <div className="fixed inset-0 z-50 flex items-center justify-center bg-black/75 p-4 backdrop-blur-xs">
      <div className="flex h-[min(680px,88vh)] w-full max-w-[920px] overflow-hidden rounded-2xl border border-white/[0.08] bg-[#111113] shadow-2xl">
        {/* Left Settings Sidebar */}
        <aside className="flex w-56 shrink-0 flex-col border-r border-white/[0.06] bg-[#161618]">
          <div className="px-4 pt-4 pb-2 text-[11px] font-medium text-zinc-500">Settings</div>

          <nav className="space-y-0.5 px-2.5">
            {navItems.map((item) => (
              <button
                key={item.id}
                type="button"
                onClick={() => setSection(item.id)}
                className={`flex w-full items-center rounded-lg px-2.5 py-1.5 text-left text-[13px] transition-colors ${
                  section === item.id
                    ? 'bg-white/[0.08] font-medium text-white'
                    : 'text-zinc-400 hover:bg-white/[0.04] hover:text-zinc-200'
                }`}
              >
                {item.label}
              </button>
            ))}
          </nav>

          <div className="px-4 pt-5 pb-1.5 text-[11px] font-medium text-zinc-500">Projects</div>
          <div className="flex-1 space-y-0.5 overflow-y-auto px-2.5">
            {accounts.map((acc) => (
              <button
                key={acc.id}
                type="button"
                onClick={() => setSection('accounts')}
                className="flex w-full items-center justify-between rounded-lg px-2.5 py-1 text-left text-[12.5px] text-zinc-400 hover:bg-white/[0.04] hover:text-zinc-200"
              >
                <span className="truncate">{acc.name}</span>
                {acc.loggedIn && <span className="h-1.5 w-1.5 shrink-0 rounded-full bg-emerald-400" />}
              </button>
            ))}
          </div>

          {/* Bottom User Profile Card */}
          <div className="border-t border-white/[0.06] p-3">
            <div className="flex items-center gap-2.5">
              <div className="flex h-7 w-7 shrink-0 items-center justify-center rounded-full bg-[#d9481f] text-xs font-semibold text-white">
                {avatarLetter}
              </div>
              <div className="min-w-0">
                <div className="truncate text-[12.5px] font-medium text-zinc-100">{displayName}</div>
                <div className="truncate text-[11px] text-zinc-500">{primaryEmail}</div>
              </div>
            </div>
          </div>
        </aside>

        {/* Right Content Area */}
        <form onSubmit={handleSubmit} className="relative flex min-w-0 flex-1 flex-col bg-[#111113]">
          <button
            type="button"
            onClick={onClose}
            title="Schliessen"
            className="absolute top-4 right-4 rounded-lg p-1.5 text-zinc-400 transition-colors hover:bg-white/[0.06] hover:text-white"
          >
            <X className="h-4 w-4" />
          </button>

          <div className="min-h-0 flex-1 overflow-y-auto px-9 py-7">
            {section === 'general' && (
              <div className="space-y-6">
                <div>
                  <h2 className="text-lg font-semibold text-white">General</h2>
                  <p className="mt-1 text-xs text-zinc-400">
                    Configure agent execution, working directories, and permissions.
                  </p>
                </div>

                {/* Interface Layout Cards */}
                <div className="space-y-2.5">
                  <div className="text-xs font-medium text-zinc-200">Interface Layout</div>
                  <div className="grid grid-cols-2 gap-3">
                    <button
                      type="button"
                      onClick={() => setLayoutChoice('knowledge')}
                      className={`rounded-xl border p-4 text-left transition-colors ${
                        layoutChoice === 'knowledge'
                          ? 'border-[#3b82f6]/50 bg-[#172236]/40'
                          : 'border-white/[0.07] bg-[#161618] hover:border-white/[0.12]'
                      }`}
                    >
                      <Briefcase className="mb-2.5 h-4 w-4 text-zinc-300" />
                      <div className="text-[13px] font-medium text-white">Knowledge Work</div>
                      <div className="mt-1 text-[11.5px] leading-relaxed text-zinc-400">
                        Simplified interface for research, writing, and everyday tasks.
                      </div>
                    </button>

                    <button
                      type="button"
                      onClick={() => setLayoutChoice('engineering')}
                      className={`rounded-xl border p-4 text-left transition-colors ${
                        layoutChoice === 'engineering'
                          ? 'border-[#3b82f6]/50 bg-[#172236]/40'
                          : 'border-white/[0.07] bg-[#161618] hover:border-white/[0.12]'
                      }`}
                    >
                      <Wrench className="mb-2.5 h-4 w-4 text-zinc-300" />
                      <div className="text-[13px] font-medium text-white">Software Engineering</div>
                      <div className="mt-1 text-[11.5px] leading-relaxed text-zinc-400">
                        Full interface for coding, developer tools, and managing agents.
                      </div>
                    </button>
                  </div>
                </div>

                {/* Global Permissions */}
                <div className="space-y-2.5">
                  <div className="text-xs font-medium text-zinc-200">Global Permissions</div>
                  <div className="divide-y divide-white/[0.06] rounded-xl border border-white/[0.07] bg-[#161618]">
                    <div className="flex items-center justify-between gap-4 px-4 py-3.5">
                      <div>
                        <div className="text-[13px] font-medium text-zinc-100">Permission preset</div>
                        <div className="text-[11.5px] text-zinc-400">
                          Controls the actions the agent can take.
                        </div>
                      </div>
                      <select
                        value={form.defaultMode}
                        onChange={(e) => setForm({ ...form, defaultMode: e.target.value })}
                        className="rounded-full border border-white/[0.08] bg-[#232327] px-3.5 py-1.5 text-xs text-zinc-200 focus:border-[#3b82f6] focus:outline-none"
                      >
                        <option value="accept-edits">Default</option>
                        <option value="auto">Auto</option>
                        <option value="plan">Plan</option>
                        <option value="bypass">Bypass</option>
                      </select>
                    </div>

                    <div className="flex items-center justify-between gap-4 px-4 py-3.5">
                      <div>
                        <div className="text-[13px] font-medium text-zinc-100">
                          Terminal permission bypass
                        </div>
                        <div className="text-[11.5px] text-zinc-400">
                          Start interactive terminals with <code className="text-zinc-300">--dangerously-skip-permissions</code>.
                        </div>
                      </div>
                      <div className="inline-flex rounded-full border border-white/[0.07] bg-[#111113] p-0.5 text-xs">
                        <button
                          type="button"
                          onClick={() => setForm({ ...form, dangerousSkipPermissions: false })}
                          className={`rounded-full px-3 py-1 transition-colors ${
                            !form.dangerousSkipPermissions
                              ? 'bg-[#2a2a2f] text-white'
                              : 'text-zinc-400 hover:text-zinc-200'
                          }`}
                        >
                          Off
                        </button>
                        <button
                          type="button"
                          onClick={() => setForm({ ...form, dangerousSkipPermissions: true })}
                          className={`rounded-full px-3 py-1 transition-colors ${
                            form.dangerousSkipPermissions
                              ? 'bg-[#2a2a2f] text-white'
                              : 'text-zinc-400 hover:text-zinc-200'
                          }`}
                        >
                          On
                        </button>
                      </div>
                    </div>

                    <div className="flex items-center justify-between gap-4 px-4 py-3.5">
                      <div className="min-w-0 flex-1">
                        <div className="text-[13px] font-medium text-zinc-100">
                          Default working directory
                        </div>
                        <div className="truncate font-mono text-[11px] text-zinc-400">
                          {form.defaultCwd || paths.realHome}
                        </div>
                      </div>
                      <button
                        type="button"
                        onClick={() => void pickFolder()}
                        className="shrink-0 rounded-full border border-white/[0.08] bg-[#232327] px-3.5 py-1.5 text-xs font-medium text-zinc-200 hover:bg-[#2c2c31]"
                      >
                        Open
                      </button>
                    </div>
                  </div>
                </div>

                {/* Profile & CLI */}
                <div className="space-y-2.5">
                  <div className="text-xs font-medium text-zinc-200">Profile &amp; CLI</div>
                  <div className="divide-y divide-white/[0.06] rounded-xl border border-white/[0.07] bg-[#161618]">
                    <div className="flex items-center justify-between gap-4 px-4 py-3.5">
                      <div>
                        <div className="text-[13px] font-medium text-zinc-100">Display name</div>
                        <div className="text-[11.5px] text-zinc-400">Shown in the welcome greeting.</div>
                      </div>
                      <input
                        type="text"
                        value={form.username}
                        onChange={(e) => setForm({ ...form, username: e.target.value })}
                        placeholder="Paul"
                        className="w-44 rounded-lg border border-white/[0.08] bg-[#111113] px-3 py-1.5 text-xs text-zinc-100 focus:border-[#3b82f6] focus:outline-none"
                      />
                    </div>

                    <div className="flex items-center justify-between gap-4 px-4 py-3.5">
                      <div className="min-w-0 flex-1">
                        <div className="flex items-center gap-2 text-[13px] font-medium text-zinc-100">
                          <span>agy CLI binary</span>
                          <span
                            className={`rounded-full px-2 py-0.5 text-[10px] font-medium ${
                              agy.found
                                ? 'bg-emerald-500/15 text-emerald-300'
                                : 'bg-red-500/15 text-red-300'
                            }`}
                          >
                            {agy.found ? `found (${agy.source})` : 'missing'}
                          </span>
                        </div>
                        <div className="mt-0.5 truncate font-mono text-[11px] text-zinc-400">
                          {form.agyPath || agy.path || 'Auto-detect'}
                        </div>
                      </div>
                      <button
                        type="button"
                        onClick={() => void pickAgyFile()}
                        className="shrink-0 rounded-full border border-white/[0.08] bg-[#232327] px-3.5 py-1.5 text-xs font-medium text-zinc-200 hover:bg-[#2c2c31]"
                      >
                        Open
                      </button>
                    </div>
                  </div>
                </div>
              </div>
            )}

            {section === 'models' && (
              <div className="space-y-6">
                <div>
                  <h2 className="text-lg font-semibold text-white">Models</h2>
                  <p className="mt-1 text-xs text-zinc-400">
                    Choose the default model and reasoning effort for new conversations.
                  </p>
                </div>

                <div className="divide-y divide-white/[0.06] rounded-xl border border-white/[0.07] bg-[#161618]">
                  <div className="flex items-center justify-between gap-4 px-4 py-3.5">
                    <div>
                      <div className="text-[13px] font-medium text-zinc-100">Default Model</div>
                      <div className="text-[11.5px] text-zinc-400">
                        Model selected when starting a new conversation.
                      </div>
                    </div>
                    <select
                      value={form.defaultModel}
                      onChange={(e) => setForm({ ...form, defaultModel: e.target.value })}
                      className="max-w-[230px] rounded-full border border-white/[0.08] bg-[#232327] px-3.5 py-1.5 text-xs text-zinc-200 focus:border-[#3b82f6] focus:outline-none"
                    >
                      {models.map((m) => (
                        <option key={m.id} value={m.id} className="bg-[#18181b]">
                          {m.label}
                        </option>
                      ))}
                    </select>
                  </div>

                  <div className="flex items-center justify-between gap-4 px-4 py-3.5">
                    <div>
                      <div className="text-[13px] font-medium text-zinc-100">Reasoning Effort</div>
                      <div className="text-[11.5px] text-zinc-400">
                        Thinking budget passed via <code className="text-zinc-300">--effort</code>.
                      </div>
                    </div>
                    <select
                      value={form.defaultEffort}
                      onChange={(e) => setForm({ ...form, defaultEffort: e.target.value })}
                      className="rounded-full border border-white/[0.08] bg-[#232327] px-3.5 py-1.5 text-xs text-zinc-200 focus:border-[#3b82f6] focus:outline-none"
                    >
                      <option value="low">Low</option>
                      <option value="medium">Medium</option>
                      <option value="high">High</option>
                      <option value="xhigh">XHigh</option>
                      <option value="max">Max</option>
                    </select>
                  </div>
                </div>
              </div>
            )}

            {section === 'accounts' && (
              <div className="space-y-6">
                <div className="flex items-center justify-between">
                  <div>
                    <h2 className="text-lg font-semibold text-white">Accounts &amp; Quotas</h2>
                    <p className="mt-1 text-xs text-zinc-400">
                      Connected Antigravity profiles and remaining weekly limits.
                    </p>
                  </div>
                  <button
                    type="button"
                    onClick={onRefreshWeekly}
                    disabled={refreshingWeekly}
                    className="inline-flex items-center gap-1.5 rounded-full border border-white/[0.08] bg-[#232327] px-3.5 py-1.5 text-xs font-medium text-zinc-200 hover:bg-[#2c2c31] disabled:opacity-50"
                  >
                    <RefreshCw className={`h-3.5 w-3.5 ${refreshingWeekly ? 'animate-spin' : ''}`} />
                    Refresh
                  </button>
                </div>

                <div className="divide-y divide-white/[0.06] rounded-xl border border-white/[0.07] bg-[#161618]">
                  {accounts.map((acc) => (
                    <div key={acc.id} className="space-y-2 px-4 py-3.5">
                      <div className="flex items-center justify-between">
                        <div>
                          <div className="text-[13px] font-medium text-zinc-100">{acc.name}</div>
                          <div className="text-[11px] text-zinc-400">
                            {acc.email || (acc.isMain ? 'Main profile' : 'Not logged in')}
                          </div>
                        </div>
                        <span
                          className={`rounded-full px-2.5 py-0.5 text-[11px] font-medium ${
                            acc.loggedIn
                              ? 'bg-emerald-500/15 text-emerald-300'
                              : 'bg-zinc-700/40 text-zinc-400'
                          }`}
                        >
                          {acc.loggedIn ? 'Connected' : 'Offline'}
                        </span>
                      </div>
                      {acc.weekly.items.map((item) => (
                        <div key={item.group} className="flex items-center gap-3 text-[11px]">
                          <span className="w-20 truncate text-zinc-400">{item.group}</span>
                          <div className="h-1.5 flex-1 overflow-hidden rounded-full bg-white/[0.07]">
                            <div
                              className="h-full rounded-full bg-[#3b82f6]"
                              style={{ width: `${item.percent}%` }}
                            />
                          </div>
                          <span className="w-9 text-right font-mono text-zinc-300">
                            {item.percent}%
                          </span>
                        </div>
                      ))}
                    </div>
                  ))}
                </div>
              </div>
            )}

            {section === 'application' && (
              <div className="space-y-6">
                <div>
                  <h2 className="text-lg font-semibold text-white">Application</h2>
                  <p className="mt-1 text-xs text-zinc-400">
                    Local storage paths and runtime environment details.
                  </p>
                </div>

                <div className="divide-y divide-white/[0.06] rounded-xl border border-white/[0.07] bg-[#161618] text-xs">
                  <div className="flex items-center justify-between gap-4 px-4 py-3.5">
                    <span className="text-zinc-400">Platform</span>
                    <span className="font-mono text-zinc-200">{agy.platform}</span>
                  </div>
                  <div className="flex items-center justify-between gap-4 px-4 py-3.5">
                    <span className="text-zinc-400">Accounts directory</span>
                    <span className="truncate font-mono text-zinc-200">{paths.accountsRoot}</span>
                  </div>
                  <div className="flex items-center justify-between gap-4 px-4 py-3.5">
                    <span className="text-zinc-400">Weekly cache directory</span>
                    <span className="truncate font-mono text-zinc-200">{paths.weeklyCacheDir}</span>
                  </div>
                </div>
              </div>
            )}
          </div>

          {/* Footer Save/Cancel */}
          <div className="flex shrink-0 items-center justify-end gap-2 border-t border-white/[0.06] bg-[#141416] px-9 py-3">
            <button
              type="button"
              onClick={onClose}
              className="rounded-lg border border-white/[0.08] px-4 py-1.5 text-xs font-medium text-zinc-300 hover:bg-white/[0.06]"
            >
              Cancel
            </button>
            <button
              type="submit"
              disabled={busy}
              className="rounded-lg bg-[#3b82f6] px-4 py-1.5 text-xs font-semibold text-white hover:bg-[#2563eb] disabled:opacity-50"
            >
              {busy ? 'Saving...' : 'Save'}
            </button>
          </div>
        </form>
      </div>
    </div>
  );
}
