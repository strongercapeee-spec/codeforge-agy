#include "main_window.hpp"

#include "browser_pane.hpp"
#include "icons.hpp"
#include "login_dialog.hpp"
#include "motion.hpp"
#include "settings_dialog.hpp"
#include "setup_dialog.hpp"
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QShortcut>
#include <QStandardPaths>
#include <QUuid>
#include <QWindow>

class TopDragBar : public QFrame {
public:
    explicit TopDragBar(QMainWindow *win, QWidget *parent = nullptr) : QFrame(parent), m_win(win) {}
protected:
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() == Qt::LeftButton) {
            if (m_win->windowHandle() && m_win->windowHandle()->startSystemMove()) return;
            m_dragPos = e->globalPosition().toPoint() - m_win->frameGeometry().topLeft();
        }
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (!m_dragPos.isNull() && (e->buttons() & Qt::LeftButton)) {
            m_win->move(e->globalPosition().toPoint() - m_dragPos);
        }
    }
    void mouseReleaseEvent(QMouseEvent *) override { m_dragPos = {}; }
    void mouseDoubleClickEvent(QMouseEvent *) override {
        if (m_win->isMaximized()) m_win->showNormal();
        else m_win->showMaximized();
    }
private:
    QMainWindow *m_win;
    QPoint m_dragPos;
};

static QWidget *makeCodeViewer(const QString &path, std::function<void(QWidget *)> onClose) {
    auto *w = new QWidget;
    w->setStyleSheet("background-color: #0b0b0d;");
    auto *vl = new QVBoxLayout(w);
    vl->setContentsMargins(0, 0, 0, 0);
    vl->setSpacing(0);

    auto *hdr = new QFrame;
    hdr->setFixedHeight(36);
    hdr->setStyleSheet("background: rgba(20, 20, 24, 0.78); border-bottom: 1px solid rgba(255,255,255,0.06);");
    auto *hl = new QHBoxLayout(hdr);
    hl->setContentsMargins(12, 0, 8, 0);
    auto *lbl = new QLabel(QFileInfo(path).fileName() + "  —  " + path);
    lbl->setStyleSheet("color: #a1a1aa; font-size: 11.5px; border: none; background: transparent;");
    hl->addWidget(lbl);
    hl->addStretch();
    GlassButton::Style icoSt{0.0, 0.10, 0.0, 6, "0px", "#a1a1aa", "#ffffff", 12, 400, false};
    auto *cb = new GlassButton("", icoSt);
    cb->setIcon(svgIcon("x", "#a1a1aa", 13));
    cb->setIconSize(QSize(13, 13));
    cb->setFixedSize(24, 24);
    QObject::connect(cb, &QPushButton::clicked, w, [w, onClose]() { onClose(w); });
    hl->addWidget(cb);
    vl->addWidget(hdr);

    auto *ed = new QPlainTextEdit;
    ed->setReadOnly(true);
    ed->setFont(QFont("JetBrains Mono, Fira Code, Consolas, monospace", 10));
    ed->setStyleSheet("QPlainTextEdit { background: #0b0b0d; color: #e4e4e7; border: none; padding: 12px 16px; }");
    QFile f(path);
    if (f.open(QIODevice::ReadOnly)) {
        const auto lines = QString::fromUtf8(f.readAll()).split('\n');
        QStringList numbered;
        for (int i = 0; i < lines.size(); ++i) {
            numbered << QString("%1  %2").arg(i + 1, 4).arg(lines[i]);
        }
        ed->setPlainText(numbered.join('\n'));
    }
    vl->addWidget(ed, 1);
    return w;
}

AntigravityMainWindow::AntigravityMainWindow(CodeForgeBackend *backend, QWidget *parent)
    : QMainWindow(parent), m_backend(backend) {
    setWindowFlags(Qt::FramelessWindowHint | Qt::Window);
    setWindowTitle("Antigravity");
    resize(1380, 860);
    setMinimumSize(960, 620);

    auto *central = new QWidget;
    setCentralWidget(central);
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto *chrome = new TopDragBar(this);
    chrome->setStyleSheet("background-color: rgba(20, 20, 24, 0.96); border-bottom: 1px solid rgba(255,255,255,0.06);");
    auto *cl = new QVBoxLayout(chrome);
    cl->setContentsMargins(0, 0, 0, 0);
    cl->setSpacing(0);

    auto *menuRow = new QWidget;
    menuRow->setFixedHeight(28);
    menuRow->setStyleSheet("background: transparent; border: none;");
    auto *ml = new QHBoxLayout(menuRow);
    ml->setContentsMargins(10, 0, 8, 0);
    ml->setSpacing(2);

    GlassButton::Style menuSt{0.0, 0.08, 0.0, 6, "3px 8px", "#a1a1aa", "#f4f4f5", 11, 400, false};
    auto addMenuBtn = [&](const QString &name, std::function<QVector<PopoverItem>()> builder) {
        auto *b = new GlassButton(name, menuSt);
        connect(b, &QPushButton::clicked, this, [this, b, builder]() {
            auto *pop = new GlassPopover(builder(), {}, 210, this);
            pop->popupAt(b, false);
        });
        ml->addWidget(b);
    };
    addMenuBtn("Antigravity", [this]() -> QVector<PopoverItem> {
        return {
            {"Settings...", [this]() { openSettings("general"); }, false, "Ctrl+,", "settings", {}, false},
            {"Run Setup Wizard...", [this]() { runSetupWizard(); }, false, "", "wrench", {}, false},
            {"Models & Usage", [this]() { openSettings("models"); }, false, "", "gauge", {}, false},
            {"Refresh Weekly Limits", [this]() { refreshWeeklyAll(); }, false, "", "refresh", {}, false},
            {"", nullptr, false, "", "", "", true},
            {"Quit", [this]() { close(); }, false, "", "x", {}, false},
        };
    });
    addMenuBtn("Workspace", [this]() -> QVector<PopoverItem> {
        return {
            {"New Conversation", [this]() { newChatPane(); }, false, "Ctrl+N", "plus", {}, false},
            {"Open File in Code Viewer", [this]() { openCodeFile(); }, false, "", "file-code", {}, false},
            {"Add Account...", [this]() { addAccount(); }, false, "", "folder-plus", {}, false},
        };
    });
    addMenuBtn("View", [this]() -> QVector<PopoverItem> {
        return {
            {"Toggle Sidebar", [this]() { toggleSidebar(); }, false, "Ctrl+B", "panel-left", {}, false},
            {"Settings", [this]() { openSettings("general"); }, false, "", "settings", {}, false},
        };
    });
    addMenuBtn("Window", [this]() -> QVector<PopoverItem> {
        return {
            {"Open 2nd Chat Side-by-Side", [this]() { splitChatPane({}); }, false, "max 2", "columns", {}, false},
        };
    });

    ml->addStretch();
    GlassButton::Style winSt{0.0, 0.09, 0.0, 6, "0px", "#a1a1aa", "#ffffff", 11, 400, false};
    for (const auto &wc : QVector<QPair<QString, std::function<void()>>>{
             {"minus", [this]() { showMinimized(); }},
             {"square", [this]() { isMaximized() ? showNormal() : showMaximized(); }},
             {"x", [this]() { close(); }},
         }) {
        auto *wb = new GlassButton("", winSt);
        wb->setIcon(svgIcon(wc.first, "#a1a1aa", 12));
        wb->setIconSize(QSize(12, 12));
        wb->setFixedSize(24, 22);
        connect(wb, &QPushButton::clicked, this, wc.second);
        ml->addWidget(wb);
    }
    cl->addWidget(menuRow);

    auto *toolbar = new QWidget;
    toolbar->setFixedHeight(32);
    toolbar->setStyleSheet("background: transparent; border: none;");
    auto *tl = new QHBoxLayout(toolbar);
    tl->setContentsMargins(12, 0, 10, 2);
    tl->setSpacing(3);
    tl->addWidget(new AntigravityLogoWidget(16));
    tl->addSpacing(6);

    auto addTb = [&](const QString &icon, const QString &tip, std::function<void()> fn) {
        auto *b = new GlassButton("", winSt);
        b->setIcon(svgIcon(icon, "#a1a1aa", 14));
        b->setIconSize(QSize(14, 14));
        b->setFixedSize(26, 24);
        b->setToolTip(tip);
        connect(b, &QPushButton::clicked, this, fn);
        tl->addWidget(b);
    };
    addTb("panel-left", "Toggle Sidebar (Ctrl+B)", [this]() { toggleSidebar(); });
    addTb("columns", "Split 2nd Chat (max 2)", [this]() { splitChatPane({}); });
    addTb("arrow-left", "Previous Pane", [this]() { if (!m_panes.isEmpty()) m_activeIdx = qMax(0, m_activeIdx - 1); });
    addTb("arrow-right", "Next Pane", [this]() { if (!m_panes.isEmpty()) m_activeIdx = qMin(m_panes.size() - 1, m_activeIdx + 1); });
    addTb("file-code", "Open File in Code Viewer", [this]() { openCodeFile(); });
    addTb("globe", "Open Built-in Browser (/browser)", [this]() { openBrowserPane(); });
    tl->addStretch();
    GlassButton::Style poolSt{0.05, 0.14, 0.08, 9, "3px 10px", "#d4d4d8", "#ffffff", 11, 500, true};
    m_poolPillBtn = new GlassButton("Pool: —", poolSt);
    m_poolPillBtn->setIcon(svgIcon("gauge", "#60a5fa", 12));
    m_poolPillBtn->setIconSize(QSize(12, 12));
    m_poolPillBtn->setToolTip("Gesamtes verfügbares Token-Quota über alle Accounts (Klick für Details)");
    connect(m_poolPillBtn, &QPushButton::clicked, this, [this]() { openSettings("models"); });
    tl->addWidget(m_poolPillBtn);
    addTb("gauge", "Models & Usage", [this]() { openSettings("models"); });
    addTb("more-vertical", "Settings (Ctrl+,)", [this]() { openSettings("general"); });
    cl->addWidget(toolbar);
    root->addWidget(chrome);

    auto *body = new QWidget;
    auto *bl = new QHBoxLayout(body);
    bl->setContentsMargins(0, 0, 0, 0);
    bl->setSpacing(0);

    m_sidebar = new AntigravitySidebar;
    connect(m_sidebar, &AntigravitySidebar::newConversationRequested, this, [this]() { newChatPane(); });
    connect(m_sidebar, &AntigravitySidebar::automationsRequested, this, [this]() { openSettings("accounts"); });
    connect(m_sidebar, &AntigravitySidebar::customizationsRequested, this, [this]() { openSettings("models"); });
    connect(m_sidebar, &AntigravitySidebar::filterRequested, this, [this]() { openSettings("accounts"); });
    connect(m_sidebar, &AntigravitySidebar::settingsRequested, this, [this]() { openSettings("general"); });
    connect(m_sidebar, &AntigravitySidebar::addAccountRequested, this, &AntigravityMainWindow::addAccount);
    connect(m_sidebar, &AntigravitySidebar::startChatForAccount, this, [this](const QString &aid) { newChatPane(aid); });
    connect(m_sidebar, &AntigravitySidebar::startTerminalForAccount, this, [this](const QString &aid) { newTerminalPane(aid); });
    connect(m_sidebar, &AntigravitySidebar::renameAccountRequested, this, &AntigravityMainWindow::renameAccount);
    connect(m_sidebar, &AntigravitySidebar::logoutAccountRequested, this, &AntigravityMainWindow::logoutAccount);
    connect(m_sidebar, &AntigravitySidebar::deleteAccountRequested, this, &AntigravityMainWindow::deleteAccount);
    connect(m_sidebar, &AntigravitySidebar::openConversationRequested, this, &AntigravityMainWindow::openConversation);
    connect(m_sidebar, &AntigravitySidebar::deleteConversationRequested, this, &AntigravityMainWindow::deleteConversation);
    connect(m_sidebar, &AntigravitySidebar::togglePinRequested, this, &AntigravityMainWindow::togglePin);
    bl->addWidget(m_sidebar);

    m_centerStack = new QStackedWidget;
    m_splitter = new QSplitter(Qt::Horizontal);
    m_splitter->setStyleSheet("QSplitter { background: #0b0b0d; } QSplitter::handle { background: rgba(255,255,255,0.06); width: 2px; }");
    m_centerStack->addWidget(m_splitter);
    bl->addWidget(m_centerStack, 1);
    root->addWidget(body, 1);

    new QShortcut(QKeySequence("Ctrl+N"), this, [this]() { newChatPane(); });
    new QShortcut(QKeySequence("Ctrl+B"), this, [this]() { toggleSidebar(); });
    new QShortcut(QKeySequence("Ctrl+,"), this, [this]() { openSettings("general"); });
    new QShortcut(QKeySequence("Escape"), this, [this]() { abortActive(); });

    m_toast = new GlassToast(this);
    reloadState();
    newChatPane();
    if (m_settings.selfTestEnabled) {
        QTimer::singleShot(250, this, [this]() { runSelfCheck(true); });
    }
    if (!m_settings.setupCompleted) {
        QTimer::singleShot(120, this, &AntigravityMainWindow::runSetupWizard);
    }
}

void AntigravityMainWindow::runSetupWizard() {
    OnboardingDialog dlg(m_settings, m_backend, [this]() { addAccount(); }, this);
    if (dlg.exec() == QDialog::Accepted) {
        m_backend->saveSettings(dlg.resultSettings());
        reloadState();
        if (m_toast) m_toast->showMessage("Setup abgeschlossen");
    }
}

AccountInfo AntigravityMainWindow::primaryAccount() const {
    for (const auto &a : m_accounts) {
        if (!a.isMain) return a;
    }
    return m_accounts.isEmpty() ? AccountInfo{"-", "Hauptlogin"} : m_accounts.first();
}

ChatPaneWidget *AntigravityMainWindow::findChatPane(const QString &paneId) const {
    for (auto *w : m_panes) {
        if (auto *cp = qobject_cast<ChatPaneWidget *>(w); cp && cp->paneId == paneId) return cp;
    }
    return nullptr;
}

void AntigravityMainWindow::reloadState() {
    m_settings = m_backend->loadSettings();
    m_accounts = m_backend->listAccounts();
    const auto convs = m_backend->listConversations();
    const auto models = m_backend->fallbackModels();

    QString activeConvId;
    if (m_activeIdx >= 0 && m_activeIdx < m_panes.size()) {
        if (auto *cp = qobject_cast<ChatPaneWidget *>(m_panes[m_activeIdx])) activeConvId = cp->conversationId;
    }
    m_sidebar->refresh(m_accounts, convs, m_settings.pinnedConversations, activeConvId, m_settings.estTokensPerAccountM);
    if (m_poolPillBtn) {
        int loggedIn = 0;
        int active = 0;
        int totalPct = 0;
        int checked = 0;
        QStringList tipLines;
        for (const auto &a : m_accounts) {
            if (!a.loggedIn) continue;
            ++loggedIn;
            const int eff = effectiveAccountQuota(a);
            if (eff >= 0) {
                ++checked;
                totalPct += eff;
                if (eff > 0) ++active;
                tipLines << QString("%1: %2 (%3 · %4% · 5h: %5%)")
                                .arg(a.name)
                                .arg(formatApproxTokens(eff, m_settings.estTokensPerAccountM))
                                .arg(formatApproxAgentLines(eff, m_settings.estTokensPerAccountM))
                                .arg(eff)
                                .arg(a.weekly.fiveHourPercent >= 0 ? QString::number(a.weekly.fiveHourPercent) : "?");
            } else {
                tipLines << QString("%1: noch nicht geprüft").arg(a.name);
            }
        }
        if (loggedIn == 0) {
            m_poolPillBtn->setText("Noch 0 Token");
        } else if (checked == 0) {
            m_poolPillBtn->setText(QString("Token: %1 Acc(s) prüfen").arg(loggedIn));
        } else {
            m_poolPillBtn->setText(QString("Noch %1 (%2 · %3/%4)")
                                       .arg(formatApproxTokens(totalPct, m_settings.estTokensPerAccountM))
                                       .arg(formatApproxAgentLines(totalPct, m_settings.estTokensPerAccountM))
                                       .arg(active)
                                       .arg(loggedIn));
        }
        m_poolPillBtn->setToolTip(tipLines.isEmpty()
            ? "Models & Usage öffnen"
            : ("Verfügbar inkl. Coding-Agent-Kontext (~1.5k Token/Zeile):\n" + tipLines.join("\n")));
    }
    for (auto *w : m_panes) {
        if (auto *cp = qobject_cast<ChatPaneWidget *>(w)) {
            cp->syncControls(m_accounts, models, m_settings.username, m_settings.sendKey == "ctrl+enter");
        }
    }
}

void AntigravityMainWindow::newChatPane(const QString &accountId, bool replaceEmpty) {
    if (m_centerStack) m_centerStack->setCurrentWidget(m_splitter);
    if (m_accounts.isEmpty()) m_accounts = m_backend->listAccounts();
    AccountInfo acc = primaryAccount();
    for (const auto &a : m_accounts) { if (a.id == accountId) { acc = a; break; } }
    const QString cwd = m_settings.defaultCwd.isEmpty() ? m_backend->realHome() : m_settings.defaultCwd;

    if (replaceEmpty) {
        for (int i = 0; i < m_panes.size(); ++i) {
            if (auto *cp = qobject_cast<ChatPaneWidget *>(m_panes[i]); cp && cp->turns.isEmpty() && !cp->isRunning()) {
                cp->accountId = acc.id;
                cp->accountName = acc.name;
                cp->cwd = cwd;
                cp->conversationId.clear();
                cp->agyConversationId.clear();
                cp->title = "New Conversation";
                m_activeIdx = i;
                reloadState();
                return;
            }
        }
    }

    // Enforce max 2 side-by-side conversations
    QVector<int> chatIndices;
    for (int i = 0; i < m_panes.size(); ++i) {
        if (qobject_cast<ChatPaneWidget *>(m_panes[i])) chatIndices.append(i);
    }
    if (chatIndices.size() >= 2) {
        const int targetIdx = chatIndices.contains(m_activeIdx) ? m_activeIdx : chatIndices.last();
        if (auto *cp = qobject_cast<ChatPaneWidget *>(m_panes[targetIdx])) {
            cp->abortTurn();
            cp->accountId = acc.id;
            cp->accountName = acc.name;
            cp->cwd = cwd;
            cp->conversationId.clear();
            cp->agyConversationId.clear();
            cp->title = "New Conversation";
            cp->turns.clear();
            cp->renderTurns();
            m_activeIdx = targetIdx;
            reloadState();
            return;
        }
    }

    const QString pid = QUuid::createUuid().toString(QUuid::WithoutBraces);
    auto *pane = new ChatPaneWidget(m_backend, pid, acc.id, acc.name, cwd,
                                    m_settings.defaultModel, m_settings.defaultEffort,
                                    m_settings.defaultMode, m_settings.username);
    connect(pane, &ChatPaneWidget::conversationUpdated, this, &AntigravityMainWindow::reloadState);
    connect(pane, &ChatPaneWidget::accountChanged, this, [this](const QString &id, const QString &aid) {
        if (auto *cp = findChatPane(id)) {
            for (const auto &a : m_accounts) {
                if (a.id == aid) {
                    cp->accountId = a.id;
                    cp->accountName = a.name;
                    cp->agyConversationId.clear();
                    break;
                }
            }
            reloadState();
        }
    });
    connect(pane, &ChatPaneWidget::openTerminalRequested, this, [this](const QString &id) {
        auto *cp = findChatPane(id);
        newTerminalPane(cp ? cp->accountId : QString{}, cp ? cp->cwd : QString{});
    });
    connect(pane, &ChatPaneWidget::openFileRequested, this, &AntigravityMainWindow::openCodeFile);
    connect(pane, &ChatPaneWidget::openUsageRequested, this, [this]() { openSettings("models"); });
    connect(pane, &ChatPaneWidget::slashActionRequested, this, [this](const QString &id, const QString &cmd) {
        if (cmd == "/new") newChatPane();
        else if (cmd == "/settings") openSettings("general");
        else if (cmd == "/usage") openSettings("models");
        else if (cmd == "/accounts") openSettings("accounts");
        else if (cmd == "/selftest") runSelfCheck(false);
        else if (cmd == "/browser" || cmd.startsWith("/browser ")) {
            openBrowserPane(cmd.mid(8).trimmed());
        } else if (cmd == "/clear") {
            if (auto *cp = findChatPane(id)) { cp->turns.clear(); cp->conversationId.clear(); cp->agyConversationId.clear(); cp->renderTurns(); }
        }
    });
    connect(pane, &ChatPaneWidget::closeRequested, this, &AntigravityMainWindow::closeChatPane);
    connect(pane, &ChatPaneWidget::deleteRequested, this, &AntigravityMainWindow::deleteChatPane);
    connect(pane, &ChatPaneWidget::splitRequested, this, &AntigravityMainWindow::splitChatPane);
    connect(pane, &ChatPaneWidget::statusToastRequested, this, [this](const QString &msg, bool err) {
        if (m_toast) m_toast->showMessage(msg, err);
    });

    m_panes.append(pane);
    m_splitter->addWidget(pane);
    m_activeIdx = m_panes.size() - 1;
    reloadState();
}

void AntigravityMainWindow::closeChatPane(const QString &paneId) {
    for (int i = 0; i < m_panes.size(); ++i) {
        if (auto *cp = qobject_cast<ChatPaneWidget *>(m_panes[i]); cp && cp->paneId == paneId) {
            cp->abortTurn();
            m_panes.removeAt(i);
            cp->setParent(nullptr);
            cp->deleteLater();
            break;
        }
    }
    if (m_panes.isEmpty()) newChatPane({}, false);
    else {
        m_activeIdx = qBound(0, m_activeIdx, m_panes.size() - 1);
        reloadState();
    }
}

void AntigravityMainWindow::deleteChatPane(const QString &paneId) {
    if (auto *cp = findChatPane(paneId)) {
        if (!cp->conversationId.isEmpty()) m_backend->deleteConversation(cp->accountId, cp->conversationId);
        closeChatPane(paneId);
    }
}

void AntigravityMainWindow::splitChatPane(const QString &paneId) {
    int chatCount = 0;
    for (auto *w : m_panes) if (qobject_cast<ChatPaneWidget *>(w)) ++chatCount;
    if (chatCount >= 2) return;
    auto *cp = findChatPane(paneId);
    newChatPane(cp ? cp->accountId : QString{}, false);
}

void AntigravityMainWindow::newTerminalPane(const QString &accountId, const QString &) {
    const auto disc = m_backend->discoverAgy(m_settings.agyPath);
    if (!disc.found) {
        QMessageBox::information(this, "Terminal", "agy CLI not found.");
        return;
    }
    AccountInfo acc = primaryAccount();
    for (const auto &a : m_accounts) { if (a.id == accountId) { acc = a; break; } }

    QString termBin;
    for (const QString &cand : {"konsole", "ptyxis", "gnome-terminal", "kgx", "kitty", "alacritty", "xfce4-terminal", "x-terminal-emulator", "xterm"}) {
        const QString found = QStandardPaths::findExecutable(cand);
        if (!found.isEmpty()) { termBin = found; break; }
    }
    if (termBin.isEmpty()) {
        QMessageBox::warning(this, "Terminal", "No terminal emulator (konsole, ptyxis, gnome-terminal, xterm) found.");
        return;
    }

    const QString isoHome = m_backend->homeFor(acc.id);
    QDir().mkpath(isoHome + "/.config");
    QDir().mkpath(isoHome + "/.local/share");
    QDir().mkpath(isoHome + "/.local/state");
    QDir().mkpath(isoHome + "/.cache");

    QStringList envCmd;
    if (acc.id != "-") {
        envCmd << "env"
               << ("HOME=" + isoHome)
               << ("USERPROFILE=" + isoHome)
               << "SSH_CONNECTION=127.0.0.1 0 127.0.0.1 0"
               << "SSH_CLIENT=127.0.0.1 0 0"
               << "SSH_TTY=codeforge-agy"
               << ("XDG_CONFIG_HOME=" + isoHome + "/.config")
               << ("XDG_DATA_HOME=" + isoHome + "/.local/share")
               << ("XDG_STATE_HOME=" + isoHome + "/.local/state")
               << ("XDG_CACHE_HOME=" + isoHome + "/.cache");
    }
    envCmd << disc.path;

    auto *p = new QProcess(this);
    p->setProcessEnvironment(m_backend->isolatedEnv(acc.id));
    p->setWorkingDirectory(m_settings.defaultCwd.isEmpty() ? m_backend->realHome() : m_settings.defaultCwd);
    connect(p, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this, p, accId = acc.id](int, QProcess::ExitStatus) {
        p->deleteLater();
        if (accId != "-") {
            if (!m_backend->isAccountLoggedIn(accId)) {
                m_backend->deleteAccount(accId);
                reloadState();
                QMessageBox::information(this, "Account Login", "Kein Login erkannt — temporäres Profil wurde wieder entfernt.");
                return;
            }
            const QString newEmail = m_backend->accountEmailFor(accId);
            if (!newEmail.isEmpty()) {
                for (const auto &other : m_backend->listAccounts()) {
                    if (other.id != accId && !other.email.isEmpty() && other.email.compare(newEmail, Qt::CaseInsensitive) == 0) {
                        m_backend->deleteAccount(accId);
                        reloadState();
                        QMessageBox::information(this, "Account vorhanden", QString("Account \"%1\" ist bereits hinzugefügt.").arg(newEmail));
                        return;
                    }
                }
            }
            m_backend->refreshWeeklyFor(accId, m_settings);
        }
        reloadState();
    });

    const QString base = QFileInfo(termBin).fileName();
    QStringList termArgs;
    if (base == "konsole") {
        termArgs << "--nofork" << "-e" << envCmd;
    } else if (base == "gnome-terminal") {
        termArgs << "--wait" << "--" << envCmd;
    } else if (base == "ptyxis" || base == "kgx") {
        termArgs << "--" << envCmd;
    } else {
        termArgs << "-e" << envCmd;
    }
    p->start(termBin, termArgs);
}

void AntigravityMainWindow::openBrowserPane(const QString &url) {
    if (!m_settings.browserEnabled) {
        if (m_toast) m_toast->showMessage("Browser ist in den Settings deaktiviert.", true);
        return;
    }
    for (auto *w : m_panes) {
        if (auto *bp = qobject_cast<BrowserPaneWidget *>(w)) {
            if (!url.isEmpty()) bp->navigateTo(url);
            return;
        }
    }
    auto *bp = new BrowserPaneWidget(this);
    connect(bp, &BrowserPaneWidget::closeRequested, this, [this, bp]() { closeAuxiliaryPane(bp); });
    connect(bp, &BrowserPaneWidget::sendUrlToAgentRequested, this, [this](const QString &u, const QString &title) {
        ChatPaneWidget *target = nullptr;
        for (auto *w : m_panes) {
            if (auto *cp = qobject_cast<ChatPaneWidget *>(w)) {
                target = cp;
                break;
            }
        }
        if (!target) {
            newChatPane({}, false);
            for (auto *w : m_panes) {
                if (auto *cp = qobject_cast<ChatPaneWidget *>(w)) {
                    target = cp;
                    break;
                }
            }
        }
        if (target) {
            const QString prompt = title.isEmpty()
                ? QString("Prüfe und analysiere diese Seite im Browser: %1").arg(u)
                : QString("Prüfe und analysiere diese Seite (%1): %2").arg(title, u);
            target->startPrompt(prompt, m_settings);
        }
    });
    if (!url.isEmpty()) bp->navigateTo(url);
    m_panes.append(bp);
    m_splitter->addWidget(bp);
}

void AntigravityMainWindow::runSelfCheck(bool silentIfOk) {
    const auto disc = m_backend->discoverAgy(m_settings.agyPath);
    const bool okDir = QFileInfo(m_backend->codeforgeHome()).isWritable();
    const int accs = m_accounts.size();
    if (okDir && disc.found && accs > 0) {
        if (!silentIfOk && m_toast) {
            m_toast->showMessage(QString("Self-Test OK · agy (%1) · %2 Account(s)").arg(disc.source).arg(accs));
        }
        return;
    }
    QStringList issues;
    if (!okDir) issues << "~/.codeforge nicht beschreibbar";
    if (!disc.found) issues << "agy CLI fehlt";
    if (accs == 0) issues << "kein Account";
    if (m_toast) {
        m_toast->showMessage("Self-Test Warnung: " + issues.join(", "), true);
    }
}

void AntigravityMainWindow::openCodeFile() {
    const QString path = QFileDialog::getOpenFileName(this, "Open File", m_settings.defaultCwd);
    if (path.isEmpty()) return;
    QWidget *cv = makeCodeViewer(path, [this](QWidget *w) { closeAuxiliaryPane(w); });
    m_panes.append(cv);
    m_splitter->addWidget(cv);
    m_activeIdx = m_panes.size() - 1;
}

void AntigravityMainWindow::closeAuxiliaryPane(QWidget *w) {
    m_panes.removeOne(w);
    w->setParent(nullptr);
    w->deleteLater();
    if (m_panes.isEmpty()) newChatPane({}, false);
}

void AntigravityMainWindow::openConversation(const QString &accountId, const QString &convId) {
    if (m_centerStack) m_centerStack->setCurrentWidget(m_splitter);
    for (int i = 0; i < m_panes.size(); ++i) {
        if (auto *cp = qobject_cast<ChatPaneWidget *>(m_panes[i]); cp && cp->conversationId == convId && cp->accountId == accountId) {
            m_activeIdx = i;
            reloadState();
            return;
        }
    }
    const auto d = m_backend->loadConversation(accountId, convId);
    newChatPane(accountId, true);
    if (auto *cp = qobject_cast<ChatPaneWidget *>(m_panes[m_activeIdx])) {
        cp->conversationId = d.conversationId;
        cp->title = d.title;
        if (!d.cwd.isEmpty()) cp->cwd = d.cwd;
        if (!d.model.isEmpty()) cp->model = d.model;
        if (!d.effort.isEmpty()) cp->effort = d.effort;
        if (!d.mode.isEmpty()) cp->mode = d.mode;
        cp->turns = d.turns;
        cp->renderTurns();
        reloadState();
    }
}

void AntigravityMainWindow::deleteConversation(const QString &accountId, const QString &convId) {
    m_backend->deleteConversation(accountId, convId);
    for (auto *w : m_panes) {
        if (auto *cp = qobject_cast<ChatPaneWidget *>(w); cp && cp->accountId == accountId && cp->conversationId == convId) {
            closeChatPane(cp->paneId);
            return;
        }
    }
    reloadState();
}

void AntigravityMainWindow::togglePin(const QString &convId) {
    if (m_settings.pinnedConversations.contains(convId)) m_settings.pinnedConversations.removeAll(convId);
    else m_settings.pinnedConversations.append(convId);
    m_backend->saveSettings(m_settings);
    reloadState();
}

void AntigravityMainWindow::toggleSidebar() {
    animateDrawerWidth(m_sidebar, !m_sidebar->isVisible(), 248);
}

void AntigravityMainWindow::openSettings(const QString &section) {
    if (m_settingsView) {
        m_centerStack->removeWidget(m_settingsView);
        m_settingsView->deleteLater();
        m_settingsView = nullptr;
    }
    m_settingsView = new AntigravitySettingsDialog(m_settings, m_backend->discoverAgy(m_settings.agyPath), m_accounts, m_backend->fallbackModels(), m_backend, this);
    m_settingsView->selectSection(section);
    connect(m_settingsView, &AntigravitySettingsDialog::refreshWeeklyRequested, this, &AntigravityMainWindow::refreshWeeklyAll);
    connect(m_settingsView, &AntigravitySettingsDialog::addAccountRequested, this, [this]() {
        addAccount();
        if (m_settingsView) m_settingsView->setAccounts(m_accounts);
    });
    connect(m_settingsView, &AntigravitySettingsDialog::loginAccountRequested, this, [this](const QString &aid) {
        const auto disc = m_backend->discoverAgy(m_settings.agyPath);
        if (disc.found) {
            AccountLoginDialog lDlg(m_backend, aid, disc.path, this);
            lDlg.exec();
            reloadState();
            if (m_settingsView) m_settingsView->setAccounts(m_accounts);
        }
    });
    connect(m_settingsView, &AntigravitySettingsDialog::accountsChanged, this, &AntigravityMainWindow::reloadState);
    connect(m_settingsView, &AntigravitySettingsDialog::settingsSaved, this, [this](const AppSettings &next) {
        m_backend->saveSettings(next);
        reloadState();
        if (m_toast) m_toast->showMessage("Settings saved");
    });
    connect(m_settingsView, &AntigravitySettingsDialog::closeRequested, this, [this]() {
        if (m_centerStack) m_centerStack->setCurrentWidget(m_splitter);
    });
    m_centerStack->addWidget(m_settingsView);
    m_centerStack->setCurrentWidget(m_settingsView);
}

void AntigravityMainWindow::refreshWeeklyAll() {
    for (const auto &a : m_accounts) m_backend->refreshWeeklyFor(a.id, m_settings);
    reloadState();
}

void AntigravityMainWindow::addAccount() {
    const auto disc = m_backend->discoverAgy(m_settings.agyPath);
    if (!disc.found) {
        if (m_toast) m_toast->showMessage("agy CLI not found", true);
        return;
    }
    for (const auto &acc : m_backend->listAccounts()) {
        if (!acc.isMain && !acc.loggedIn) m_backend->deleteAccount(acc.id);
    }
    const auto created = m_backend->createAccount("");
    AccountLoginDialog dlg(m_backend, created.id, disc.path, this);
    if (dlg.exec() != QDialog::Accepted || !m_backend->isAccountLoggedIn(created.id)) {
        m_backend->deleteAccount(created.id);
        reloadState();
        if (m_toast) m_toast->showMessage("Login cancelled", false);
        return;
    }
    const QString newEmail = m_backend->accountEmailFor(created.id);
    if (!newEmail.isEmpty()) {
        for (const auto &other : m_backend->listAccounts()) {
            if (other.id != created.id && !other.email.isEmpty() && other.email.compare(newEmail, Qt::CaseInsensitive) == 0) {
                m_backend->deleteAccount(created.id);
                reloadState();
                if (m_toast) m_toast->showMessage("Account already added: " + newEmail, false);
                return;
            }
        }
    }
    m_backend->refreshWeeklyFor(created.id, m_settings);
    reloadState();
    if (m_toast) m_toast->showMessage("Added " + (newEmail.isEmpty() ? created.name : newEmail), false);
}

void AntigravityMainWindow::renameAccount(const QString &) {}

void AntigravityMainWindow::logoutAccount(const QString &accountId) {
    m_backend->logoutAccount(accountId);
    reloadState();
    if (m_toast) m_toast->showMessage("Logged out", false);
}

void AntigravityMainWindow::deleteAccount(const QString &accountId) {
    m_backend->deleteAccount(accountId);
    reloadState();
    if (m_toast) m_toast->showMessage("Account removed", false);
}

void AntigravityMainWindow::abortActive() {
    if (m_activeIdx >= 0 && m_activeIdx < m_panes.size()) {
        if (auto *cp = qobject_cast<ChatPaneWidget *>(m_panes[m_activeIdx])) cp->abortTurn();
    }
}
