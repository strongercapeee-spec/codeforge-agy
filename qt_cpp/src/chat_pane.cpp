#include "chat_pane.hpp"

#include "icons.hpp"
#include "motion.hpp"
#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScrollBar>
#include <QTextBrowser>
#include <QUuid>

static QString fmtTokens(int n) {
    if (n <= 0) return "0";
    return n >= 1000 ? QString::number(n / 1000.0, 'f', 1) + "k" : QString::number(n);
}

class CollapsibleBlock : public QFrame {
public:
    CollapsibleBlock(const QString &title, const QString &body, const QString &dotColor = "#3b82f6", QWidget *parent = nullptr)
        : QFrame(parent) {
        setStyleSheet("QFrame { background-color: rgba(255,255,255,0.025); border: 1px solid rgba(255,255,255,0.06); border-radius: 10px; }");
        auto *vl = new QVBoxLayout(this);
        vl->setContentsMargins(10, 6, 10, 6);
        vl->setSpacing(4);

        auto *row = new QHBoxLayout;
        row->setSpacing(8);
        auto *dot = new QFrame;
        dot->setFixedSize(6, 6);
        dot->setStyleSheet(QString("background-color: %1; border-radius: 3px; border: none;").arg(dotColor));
        row->addWidget(dot);

        m_btn = new QPushButton(title);
        m_btn->setIcon(svgIcon("chevron-right", "#71717a", 13));
        m_btn->setIconSize(QSize(13, 13));
        m_btn->setCursor(Qt::PointingHandCursor);
        m_btn->setStyleSheet("QPushButton { background: transparent; color: #a1a1aa; border: none; text-align: left; font-family: monospace; font-size: 11.5px; } QPushButton:hover { color: #f4f4f5; }");
        row->addWidget(m_btn, 1);
        vl->addLayout(row);

        m_body = new QLabel(body.trimmed());
        m_body->setWordWrap(true);
        m_body->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_body->setStyleSheet("color: #a1a1aa; font-family: monospace; font-size: 11px; border: none; padding-left: 14px;");
        m_body->setVisible(false);
        vl->addWidget(m_body);

        connect(m_btn, &QPushButton::clicked, this, [this]() {
            m_expanded = !m_expanded;
            m_body->setVisible(m_expanded);
            m_btn->setIcon(svgIcon(m_expanded ? "chevron-down" : "chevron-right", "#71717a", 13));
        });
    }

private:
    bool m_expanded = false;
    QPushButton *m_btn;
    QLabel *m_body;
};

ChatPaneWidget::ChatPaneWidget(CodeForgeBackend *backend,
                               const QString &paneId,
                               const QString &accountId,
                               const QString &accountName,
                               const QString &cwd,
                               const QString &model,
                               const QString &effort,
                               const QString &mode,
                               const QString &username,
                               QWidget *parent)
    : QWidget(parent),
      paneId(paneId),
      accountId(accountId),
      accountName(accountName),
      cwd(cwd),
      model(model),
      effort(effort),
      mode(mode),
      m_backend(backend),
      m_username(username) {
    setStyleSheet("background-color: #0b0b0d;");
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_stack = new QStackedWidget;
    root->addWidget(m_stack, 1);

    // Welcome page
    auto *welcome = new QWidget;
    auto *wl = new QVBoxLayout(welcome);
    wl->setContentsMargins(24, 40, 24, 28);
    wl->addStretch(2);
    wl->addWidget(new AntigravityLogoWidget(58), 0, Qt::AlignCenter);

    m_greetingLbl = new QLabel(QString("Hey %1, what should we build today?").arg(username.isEmpty() ? accountName : username));
    m_greetingLbl->setAlignment(Qt::AlignCenter);
    m_greetingLbl->setStyleSheet("color: #f4f4f5; font-size: 21px; font-weight: 400; margin-top: 14px; background: transparent;");
    wl->addWidget(m_greetingLbl);
    wl->addStretch(2);

    auto *wcWrap = new QHBoxLayout;
    wcWrap->setContentsMargins(0, 0, 0, 0);
    wcWrap->addStretch(1);
    m_welcomeComposer = new ComposerCard;
    wireComposer(m_welcomeComposer);
    wcWrap->addWidget(m_welcomeComposer, 10);
    wcWrap->addStretch(1);
    wl->addLayout(wcWrap);
    m_stack->addWidget(welcome);

    // Chat page
    auto *chatPage = new QWidget;
    auto *cl = new QVBoxLayout(chatPage);
    cl->setContentsMargins(0, 0, 0, 0);
    cl->setSpacing(0);

    auto *hdr = new QFrame;
    hdr->setFixedHeight(36);
    hdr->setStyleSheet("background: rgba(20, 20, 24, 0.72); border-bottom: 1px solid rgba(255,255,255,0.05);");
    auto *chl = new QHBoxLayout(hdr);
    chl->setContentsMargins(14, 0, 10, 0);
    chl->setSpacing(4);
    m_chatTitleLbl = new QLabel(title);
    m_chatTitleLbl->setStyleSheet("color: #d4d4d8; font-size: 12.5px; font-weight: 500; border: none; background: transparent;");
    chl->addWidget(m_chatTitleLbl);
    chl->addStretch();

    GlassButton::Style icoSt{0.0, 0.10, 0.0, 7, "0px", "#71717a", "#ffffff", 12, 400, false};
    auto *splitBtn = new GlassButton("", icoSt);
    splitBtn->setIcon(svgIcon("columns", "#71717a", 13));
    splitBtn->setIconSize(QSize(13, 13));
    splitBtn->setFixedSize(24, 24);
    splitBtn->setToolTip("2. Chat daneben oeffnen (max. 2)");
    connect(splitBtn, &QPushButton::clicked, this, [this]() { emit splitRequested(this->paneId); });
    chl->addWidget(splitBtn);

    auto *delBtn = new GlassButton("", icoSt);
    delBtn->setIcon(svgIcon("trash", "#71717a", 13));
    delBtn->setIconSize(QSize(13, 13));
    delBtn->setFixedSize(24, 24);
    delBtn->setToolTip("Konversation loeschen");
    connect(delBtn, &QPushButton::clicked, this, [this]() { emit deleteRequested(this->paneId); });
    chl->addWidget(delBtn);

    auto *closeBtn = new GlassButton("", icoSt);
    closeBtn->setIcon(svgIcon("x", "#71717a", 13));
    closeBtn->setIconSize(QSize(13, 13));
    closeBtn->setFixedSize(24, 24);
    closeBtn->setToolTip("Pane schliessen");
    connect(closeBtn, &QPushButton::clicked, this, [this]() { emit closeRequested(this->paneId); });
    chl->addWidget(closeBtn);
    cl->addWidget(hdr);

    m_scroll = new QScrollArea;
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setStyleSheet("background: #0b0b0d; border: none;");
    auto *host = new QWidget;
    host->setStyleSheet("background: #0b0b0d;");
    auto *ohl = new QHBoxLayout(host);
    ohl->setContentsMargins(24, 18, 24, 18);
    ohl->addStretch();

    m_transcriptCol = new QWidget;
    m_transcriptCol->setMaximumWidth(720);
    m_transcriptCol->setMinimumWidth(240);
    m_transcriptCol->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_transcriptLayout = new QVBoxLayout(m_transcriptCol);
    m_transcriptLayout->setContentsMargins(0, 0, 0, 0);
    m_transcriptLayout->setSpacing(16);
    m_transcriptLayout->addStretch();
    ohl->addWidget(m_transcriptCol, 1);
    ohl->addStretch();
    m_scroll->setWidget(host);
    cl->addWidget(m_scroll, 1);

    auto *sb = m_scroll->verticalScrollBar();
    connect(sb, &QScrollBar::valueChanged, this, [this, sb](int v) {
        if (m_rendering) return;
        m_savedScrollVal = v;
        m_stickToBottom = (sb->maximum() <= 0) || (v >= sb->maximum() - 40);
    });
    connect(sb, &QScrollBar::rangeChanged, this, [this, sb](int, int max) {
        if (max <= 0) return;
        const bool wasRendering = m_rendering;
        m_rendering = true;
        if (m_stickToBottom) {
            sb->setValue(max);
            m_savedScrollVal = max;
        } else {
            sb->setValue(qBound(0, m_savedScrollVal, max));
        }
        m_rendering = wasRendering;
    });

    m_renderThrottle = new QTimer(this);
    m_renderThrottle->setSingleShot(true);
    m_renderThrottle->setInterval(60);
    connect(m_renderThrottle, &QTimer::timeout, this, &ChatPaneWidget::renderTurns);

    auto *dock = new QWidget;
    dock->setStyleSheet("background: #0b0b0d;");
    auto *dl = new QHBoxLayout(dock);
    dl->setContentsMargins(16, 4, 16, 16);
    dl->addStretch(1);
    m_chatComposer = new ComposerCard;
    wireComposer(m_chatComposer);
    dl->addWidget(m_chatComposer, 10);
    dl->addStretch(1);
    cl->addWidget(dock);
    m_stack->addWidget(chatPage);

    m_timer = new QTimer(this);
    m_timer->setInterval(1000);
    connect(m_timer, &QTimer::timeout, this, &ChatPaneWidget::tickStatus);
}

ChatPaneWidget::~ChatPaneWidget() {
    if (m_proc) {
        m_proc->disconnect(this);
    }
    abortTurn();
}

void ChatPaneWidget::wireComposer(ComposerCard *c) {
    connect(c, &ComposerCard::sendRequested, this, [this](const QString &p) {
        startPrompt(p, m_backend->loadSettings());
    });
    connect(c, &ComposerCard::abortRequested, this, &ChatPaneWidget::abortTurn);
    connect(c, &ComposerCard::accountChanged, this, [this](const QString &aid) {
        emit accountChanged(paneId, aid);
    });
    connect(c, &ComposerCard::cwdChanged, this, [this](const QString &d) { cwd = d; });
    connect(c, &ComposerCard::modelChanged, this, [this](const QString &m) { model = m; });
    connect(c, &ComposerCard::effortChanged, this, [this](const QString &e) { effort = e; });
    connect(c, &ComposerCard::modeChanged, this, [this](const QString &md) { mode = md; });
    connect(c, &ComposerCard::openTerminalRequested, this, [this]() { emit openTerminalRequested(paneId); });
    connect(c, &ComposerCard::openFileRequested, this, &ChatPaneWidget::openFileRequested);
    connect(c, &ComposerCard::openUsageRequested, this, &ChatPaneWidget::openUsageRequested);
    connect(c, &ComposerCard::slashActionRequested, this, [this](const QString &cmd) { emit slashActionRequested(paneId, cmd); });
    connect(c, &ComposerCard::statusToastRequested, this, &ChatPaneWidget::statusToastRequested);
}

void ChatPaneWidget::syncControls(const QVector<AccountInfo> &accounts,
                                  const QVector<AgyModelInfo> &models,
                                  const QString &username,
                                  bool sendWithCtrl) {
    m_username = username;
    m_greetingLbl->setText(QString("Hey %1, what should we build today?").arg(username.isEmpty() ? accountName : username));
    m_chatTitleLbl->setText(title);
    for (auto *c : {m_welcomeComposer, m_chatComposer}) {
        c->setAccounts(accounts, accountId);
        c->setCwd(cwd);
        c->setModels(models, model);
        c->setEffort(effort);
        c->setMode(mode);
        c->setSendWithCtrl(sendWithCtrl);
        c->setRunning(isRunning());
    }
}

void ChatPaneWidget::renderTurns() {
    const bool empty = turns.isEmpty() && !isRunning();
    m_stack->setCurrentIndex(empty ? 0 : 1);
    m_chatTitleLbl->setText(title);
    if (empty) return;

    m_rendering = true;
    m_scroll->setUpdatesEnabled(false);
    while (QLayoutItem *it = m_transcriptLayout->takeAt(0)) {
        if (it->widget()) it->widget()->deleteLater();
        delete it;
    }
    m_liveStatusLbl = nullptr;

    for (const auto &t : turns) {
        if (!t.prompt.isEmpty()) {
            auto *wrap = new QWidget;
            auto *row = new QHBoxLayout(wrap);
            row->setContentsMargins(0, 0, 0, 0);
            row->addStretch();
            auto *bubble = new QLabel(t.prompt);
            bubble->setWordWrap(true);
            bubble->setTextInteractionFlags(Qt::TextSelectableByMouse);
            bubble->setStyleSheet(
                "background-color: rgba(34, 34, 40, 0.90); color: #f4f4f5; border: 1px solid rgba(255,255,255,0.08); "
                "border-radius: 15px; padding: 9px 14px; font-size: 13.5px;"
            );
            row->addWidget(bubble);
            m_transcriptLayout->addWidget(wrap);
        }

        if (!t.reasoning.trimmed().isEmpty()) {
            m_transcriptLayout->addWidget(new CollapsibleBlock("Thought process", t.reasoning));
        }
        for (const auto &tool : t.tools) {
            const QString col = tool.status == "done" ? "#34d399" : tool.status == "error" ? "#ef4444" : "#3b82f6";
            m_transcriptLayout->addWidget(new CollapsibleBlock(tool.title + " (" + tool.status + ")", tool.output.isEmpty() ? tool.summary : tool.output, col));
        }

        if (!t.response.trimmed().isEmpty()) {
            auto *md = new QTextBrowser;
            md->setOpenExternalLinks(true);
            md->setFrameShape(QFrame::NoFrame);
            md->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            md->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            md->setStyleSheet("QTextBrowser { background: transparent; color: #e4e4e7; font-size: 13.5px; border: none; }");
            md->setMarkdown(t.response);
            md->document()->setTextWidth(660);
            md->setFixedHeight(qMax(28, qRound(md->document()->size().height()) + 12));
            m_transcriptLayout->addWidget(md);

            auto *actW = new QWidget;
            auto *ar = new QHBoxLayout(actW);
            ar->setContentsMargins(0, 0, 0, 0);
            ar->setSpacing(4);
            GlassButton::Style actSt{0.0, 0.08, 0.0, 6, "0px", "#71717a", "#e4e4e7", 11, 400, false};
            auto *copyB = new GlassButton("", actSt);
            copyB->setIcon(svgIcon("copy", "#71717a", 13));
            copyB->setIconSize(QSize(13, 13));
            copyB->setFixedSize(24, 24);
            connect(copyB, &QPushButton::clicked, this, [resp = t.response]() { QApplication::clipboard()->setText(resp); });
            ar->addWidget(copyB);

            for (const QString &in : {"thumbs-up", "thumbs-down"}) {
                auto *ib = new GlassButton("", actSt);
                ib->setIcon(svgIcon(in, "#71717a", 13));
                ib->setIconSize(QSize(13, 13));
                ib->setFixedSize(24, 24);
                ar->addWidget(ib);
            }
            QString metaTxt = t.durationSecs > 0
                ? QString("Worked for %1s · ↓ %2 out").arg(t.durationSecs, 0, 'f', 1).arg(fmtTokens(t.outputTokens))
                : "just now";
            const int totalIn = t.inputTokens + t.cacheTokens;
            if (totalIn > 0) metaTxt += QString(" · ↑ %1 in/cache").arg(fmtTokens(totalIn));
            if (t.costUsd > 0.0) metaTxt += QString(" · $%1").arg(t.costUsd, 0, 'f', t.costUsd >= 0.10 ? 2 : 4);
            auto *meta = new QLabel(metaTxt);
            const QString metaCol = t.costUsd >= 1.0 ? "#f87171" : (t.costUsd >= 0.25 ? "#fbbf24" : "#71717a");
            meta->setStyleSheet(QString("color: %1; font-size: 11px; margin-left: 6px;").arg(metaCol));
            ar->addWidget(meta);
            ar->addStretch();
            m_transcriptLayout->addWidget(actW);
        }

        if (!t.error.isEmpty()) {
            auto *errBox = new QFrame;
            errBox->setStyleSheet(
                "QFrame { background: rgba(239,68,68,0.10); border: 1px solid rgba(239,68,68,0.32); border-radius: 12px; }"
            );
            auto *ebl = new QVBoxLayout(errBox);
            ebl->setContentsMargins(13, 10, 13, 10);
            ebl->setSpacing(6);

            const QString lowErr = t.error.toLower();
            const bool isEligibility = lowErr.contains("eligibility") || lowErr.contains("verify your account") || lowErr.contains("not eligible");
            if (isEligibility) {
                auto *hdr = new QLabel("Account-Verifizierung erforderlich (Eligibility-Check)");
                hdr->setStyleSheet("color: #fecaca; font-size: 12.5px; font-weight: 600; border: none; background: transparent;");
                auto *hint = new QLabel("Hinweis: Der continue?plt=-Link von Google läuft im Browser oft mit Fehler 400 ab. Bitte Account neu einloggen oder anderen Account wählen.");
                hint->setWordWrap(true);
                hint->setStyleSheet("color: #fca5a5; font-size: 11.5px; border: none; background: transparent;");
                ebl->addWidget(hdr);
                ebl->addWidget(hint);
            }

            auto *errText = new QTextBrowser;
            errText->setOpenExternalLinks(true);
            errText->setFrameShape(QFrame::NoFrame);
            errText->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
            errText->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            errText->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            errText->setStyleSheet("QTextBrowser { background: transparent; color: #fca5a5; font-size: 12px; border: none; }");
            errText->setPlainText(t.error);
            errText->document()->setTextWidth(636);
            errText->setFixedHeight(qMax(24, qRound(errText->document()->size().height()) + 6));
            ebl->addWidget(errText);

            if (isEligibility) {
                auto *btnRow = new QHBoxLayout;
                btnRow->setContentsMargins(0, 2, 0, 0);
                btnRow->setSpacing(8);
                auto *switchBtn = new QPushButton("Anderen Account wählen");
                switchBtn->setCursor(Qt::PointingHandCursor);
                switchBtn->setStyleSheet(
                    "QPushButton { background: rgba(255,255,255,0.10); color: #ffffff; border: 1px solid rgba(255,255,255,0.18); "
                    "border-radius: 10px; padding: 4px 12px; font-size: 11.5px; font-weight: 500; }"
                    "QPushButton:hover { background: rgba(255,255,255,0.18); }"
                );
                connect(switchBtn, &QPushButton::clicked, this, [this]() {
                    const auto accs = m_backend->listAccounts();
                    for (const auto &cand : accs) {
                        if (cand.id != accountId && cand.loggedIn) {
                            accountId = cand.id;
                            accountName = cand.name;
                            agyConversationId.clear();
                            emit accountChanged(paneId, cand.id);
                            emit statusToastRequested("Gewechselt zu " + cand.name, false);
                            return;
                        }
                    }
                    emit slashActionRequested(paneId, "/accounts");
                });
                auto *accBtn = new QPushButton("Accounts öffnen");
                accBtn->setCursor(Qt::PointingHandCursor);
                accBtn->setStyleSheet(
                    "QPushButton { background: rgba(59,130,246,0.22); color: #bfdbfe; border: 1px solid rgba(59,130,246,0.40); "
                    "border-radius: 10px; padding: 4px 12px; font-size: 11.5px; font-weight: 500; }"
                    "QPushButton:hover { background: rgba(59,130,246,0.35); color: #ffffff; }"
                );
                connect(accBtn, &QPushButton::clicked, this, [this]() {
                    emit slashActionRequested(paneId, "/accounts");
                });
                btnRow->addWidget(switchBtn);
                btnRow->addWidget(accBtn);
                btnRow->addStretch();
                ebl->addLayout(btnRow);
            }
            m_transcriptLayout->addWidget(errBox);
        }

        if (t.status == "running") {
            const qint64 secs = m_elapsed.isValid() ? m_elapsed.elapsed() / 1000 : 0;
            m_liveStatusLbl = new QLabel(QString("Working... (esc to interrupt · %1s · ↓ %2 tokens)").arg(secs).arg(fmtTokens(t.outputTokens + t.thinkingTokens)));
            m_liveStatusLbl->setStyleSheet("color: #60a5fa; font-family: monospace; font-size: 11.5px;");
            m_transcriptLayout->addWidget(m_liveStatusLbl);
        }
    }

    m_transcriptLayout->addStretch();
    m_scroll->setUpdatesEnabled(true);
    QTimer::singleShot(0, this, [this]() {
        auto *sb = m_scroll->verticalScrollBar();
        if (m_stickToBottom) {
            sb->setValue(sb->maximum());
            m_savedScrollVal = sb->maximum();
        } else {
            sb->setValue(qBound(0, m_savedScrollVal, sb->maximum()));
        }
        m_rendering = false;
    });
}

void ChatPaneWidget::startPrompt(const QString &prompt, const AppSettings &settings) {
    if (m_proc) return;
    m_lastSettings = settings;
    const bool useClaudeCode = isClaudeCodeModel(model);
    const auto disc = useClaudeCode
        ? m_backend->discoverClaude(settings.claudePath)
        : m_backend->discoverAgy(settings.agyPath);

    // Pre-flight check: if current account's cached quota for this model family is 0%, switch immediately
    if (!useClaudeCode) {
        const bool isClaude = model.toLower().contains("claude");
        const QString targetGroup = isClaude ? "Claude/GPT" : "Gemini";
        const auto curWeekly = m_backend->loadWeeklyStatus(accountId);
        int curPct = -1;
        for (const auto &it : curWeekly.items) {
            if (it.group == targetGroup) { curPct = it.percent; break; }
        }
        if (curPct == 0 && settings.autoFailover) {
            for (const auto &cand : m_backend->listAccounts()) {
                if (cand.id == accountId || !cand.loggedIn) continue;
                int candPct = 100;
                for (const auto &it : cand.weekly.items) {
                    if (it.group == targetGroup) { candPct = it.percent; break; }
                }
                if (candPct > 0) {
                    accountId = cand.id;
                    accountName = cand.name;
                    agyConversationId.clear();
                    emit accountChanged(paneId, cand.id);
                    break;
                }
            }
        }
    }

    ChatTurn turn;
    turn.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    turn.prompt = prompt;
    turn.model = model;
    turn.effort = effort;
    turn.mode = mode;
    turn.status = "running";
    turn.createdAt = QDateTime::currentMSecsSinceEpoch();
    if (turns.isEmpty()) title = prompt.left(48);

    if (!disc.found) {
        turn.status = "error";
        turn.error = useClaudeCode
            ? "`claude` CLI wurde nicht gefunden. Bitte in Settings > Claude Code pruefen."
            : "`agy` CLI wurde nicht gefunden. Bitte in Settings > General pruefen.";
        turns.append(turn);
        renderTurns();
        return;
    }

    if (useClaudeCode && settings.anthropicApiKey.trimmed().isEmpty()
        && qEnvironmentVariable("ANTHROPIC_API_KEY").trimmed().isEmpty()
        && qEnvironmentVariable("ANTHROPIC_AUTH_TOKEN").trimmed().isEmpty()) {
        turn.status = "error";
        turn.error = "Kein Anthropic API-Key gesetzt. Bitte unter Settings > Claude Code eintragen.";
        turns.append(turn);
        renderTurns();
        return;
    }

    turns.append(turn);
    m_aborted = false;
    m_stickToBottom = true;
    m_stdoutBuf.clear();
    m_elapsed.start();
    m_timer->start();

    QStringList args;
    if (useClaudeCode) {
        const QString claudeModel = model.mid(QString("claude-code:").size());
        args << "-p" << prompt << "--output-format" << "stream-json" << "--verbose";
        if (!claudeModel.isEmpty()) args << "--model" << claudeModel;
        if (!effort.trimmed().isEmpty() && effort != "xhigh" && effort != "max") {
            args << "--effort" << effort.trimmed();
        }
        if (!agyConversationId.isEmpty()) {
            args << "--resume" << agyConversationId;
        }
        if (mode == "bypass") args << "--dangerously-skip-permissions";
        else if (mode == "accept-edits") args << "--permission-mode" << "acceptEdits";
        else if (mode == "plan") args << "--permission-mode" << "plan";
    } else {
        args = {"--output-format", "stream-json"};
        if (!model.trimmed().isEmpty() && model.trimmed() != "default") {
            args << "--model" << model.trimmed();
        }
        bool baked = false;
        for (const QString &suf : {"-low", "-medium", "-high", "-xhigh", "-max"}) {
            if (model.trimmed().endsWith(suf)) { baked = true; break; }
        }
        if (!effort.trimmed().isEmpty() && !baked) {
            args << "--effort" << effort.trimmed();
        }
        if (!agyConversationId.isEmpty()) {
            args << "--conversation" << agyConversationId;
        }
        if (mode == "bypass") args << "--dangerously-skip-permissions";
        else if (mode == "accept-edits") args << "--mode" << "accept-edits";
        else if (mode == "plan" || mode == "auto") args << "--mode" << mode;
        if (!settings.extraArgs.trimmed().isEmpty()) {
            args << settings.extraArgs.trimmed().split(' ', Qt::SkipEmptyParts);
        }
        args << ("-p=" + prompt);
    }

    m_proc = new QProcess(this);
    m_proc->setProcessEnvironment(useClaudeCode ? m_backend->claudeEnv(accountId, settings) : m_backend->isolatedEnv(accountId));
    m_proc->setWorkingDirectory(QDir(cwd).exists() ? cwd : m_backend->realHome());
    m_proc->setStandardInputFile(QProcess::nullDevice());
    connect(m_proc, &QProcess::readyReadStandardOutput, this, &ChatPaneWidget::onStdoutReady);
    connect(m_proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, &ChatPaneWidget::onProcFinished);

    renderTurns();
    m_welcomeComposer->setRunning(true);
    m_chatComposer->setRunning(true);
    m_proc->start(disc.path, args);
}

void ChatPaneWidget::abortTurn() {
    if (!m_proc) return;
    m_aborted = true;
    m_proc->terminate();
    if (!m_proc->waitForFinished(1500)) m_proc->kill();
}

void ChatPaneWidget::onStdoutReady() {
    if (!m_proc) return;
    m_stdoutBuf.append(m_proc->readAllStandardOutput());
    int nl;
    while ((nl = m_stdoutBuf.indexOf('\n')) != -1) {
        const QString line = QString::fromUtf8(m_stdoutBuf.left(nl)).trimmed();
        m_stdoutBuf.remove(0, nl + 1);
        if (!line.isEmpty()) processJsonLine(line);
    }
    if (m_renderThrottle && !m_renderThrottle->isActive()) {
        m_renderThrottle->start();
    }
}

void ChatPaneWidget::processJsonLine(const QString &line) {
    if (turns.isEmpty()) return;
    auto &turn = turns.last();
    const auto doc = QJsonDocument::fromJson(line.toUtf8());
    if (!doc.isObject()) {
        turn.response += line + "\n";
        return;
    }
    const auto o = doc.object();
    const QString cid = o.value("conversation_id").toString(o.value("session_id").toString());
    if (!cid.isEmpty()) agyConversationId = cid;

    const QString evName = o.value("event").toString(o.value("type").toString());
    if (evName == "assistant") {
        const auto msg = o.value("message").toObject();
        const bool isApiErr = o.value("is_api_error_message").toBool(false);
        if (msg.contains("usage")) {
            const auto u = msg.value("usage").toObject();
            turn.inputTokens = u.value("input_tokens").toInt(turn.inputTokens);
            turn.outputTokens = u.value("output_tokens").toInt(turn.outputTokens);
            const int cSum = u.value("cache_creation_input_tokens").toInt(0) + u.value("cache_read_input_tokens").toInt(0);
            if (cSum > 0) turn.cacheTokens = cSum;
        }
        for (const auto &bv : msg.value("content").toArray()) {
            const auto b = bv.toObject();
            const QString bt = b.value("type").toString();
            if (bt == "text") {
                if (isApiErr) {
                    if (!turn.error.isEmpty()) turn.error += "\n";
                    turn.error += b.value("text").toString();
                } else {
                    turn.response += b.value("text").toString();
                }
            } else if (bt == "thinking") {
                turn.reasoning += b.value("thinking").toString();
            } else if (bt == "tool_use") {
                const QString tid = b.value("id").toString();
                const QString tname = b.value("name").toString("tool");
                const QString summary = QString::fromUtf8(QJsonDocument(b.value("input").toObject()).toJson(QJsonDocument::Compact));
                turn.tools.append({tid, tname, tname, summary, "running", ""});
            }
        }
    } else if (evName == "user") {
        const auto msg = o.value("message").toObject();
        for (const auto &bv : msg.value("content").toArray()) {
            const auto b = bv.toObject();
            if (b.value("type").toString() == "tool_result") {
                const QString tid = b.value("tool_use_id").toString();
                const bool isErr = b.value("is_error").toBool(false);
                QString out = b.value("content").toString();
                if (out.isEmpty() && b.value("content").isArray()) {
                    for (const auto &cv : b.value("content").toArray()) {
                        out += cv.toObject().value("text").toString();
                    }
                }
                for (auto &tool : turn.tools) {
                    if (tool.id == tid) {
                        tool.status = isErr ? "error" : "done";
                        tool.output = out;
                    }
                }
            }
        }
    } else if (evName == "step_update") {
        const auto su = o.value("step_update").toObject();
        const QString scid = su.value("conversation_id").toString();
        if (!scid.isEmpty()) agyConversationId = scid;
        if (su.contains("usage")) {
            const auto u = su.value("usage").toObject();
            turn.inputTokens = u.value("input_tokens").toInt(turn.inputTokens);
            turn.outputTokens = u.value("output_tokens").toInt(turn.outputTokens);
            turn.thinkingTokens = u.value("thinking_tokens").toInt(turn.thinkingTokens);
        }
        const QString st = su.value("step_type").toString();
        const QString state = su.value("state").toString();
        const QString tid = "agy-step-" + QString::number(su.value("step_index").toInt());
        if (st == "agent_response") {
            turn.reasoning += su.value("thinking_delta").toString();
            turn.response += su.value("text_delta").toString();
        } else if (st == "thinking" || st == "reasoning") {
            turn.reasoning += su.value("thinking_delta").toString(su.value("text_delta").toString());
        } else if (st == "tool") {
            const auto ti = su.value("tool_info").toObject();
            const QString tname = su.value("tool_name").toString(ti.value("name").toString("tool"));
            if (state == "ACTIVE") {
                turn.tools.append({tid, tname, tname, "Running...", "running", ""});
            } else if (state == "DONE") {
                const QString out = ti.value("output").toString();
                const QString statusStr = ti.contains("error") ? "error" : "done";
                for (auto &tool : turn.tools) {
                    if (tool.id == tid) { tool.status = statusStr; tool.output = out; }
                }
            }
        }
    } else if (evName == "result") {
        if (o.value("result").isObject()) {
            const auto res = o.value("result").toObject();
            if (res.contains("error")) turn.error = res.value("error").toString();
            else if (turn.response.isEmpty()) turn.response = res.value("response").toString();
            if (res.contains("usage")) {
                const auto u = res.value("usage").toObject();
                turn.inputTokens = u.value("input_tokens").toInt(turn.inputTokens);
                turn.outputTokens = u.value("output_tokens").toInt(turn.outputTokens);
                turn.thinkingTokens = u.value("thinking_tokens").toInt(turn.thinkingTokens);
            }
        } else {
            const QString resStr = o.value("result").toString();
            if (o.value("is_error").toBool(false)) {
                QString errMsg = resStr;
                if (errMsg.isEmpty() && o.value("errors").isArray()) {
                    QStringList errs;
                    for (const auto &ev : o.value("errors").toArray()) {
                        if (ev.isString()) errs << ev.toString();
                        else if (ev.isObject()) errs << ev.toObject().value("message").toString();
                    }
                    errMsg = errs.join("\n").trimmed();
                }
                if (errMsg.isEmpty()) errMsg = o.value("error").toString();
                if (errMsg.isEmpty()) {
                    const int st = o.value("api_error_status").toInt(0);
                    const QString sub = o.value("subtype").toString();
                    errMsg = st > 0
                        ? QString("Claude Code API Fehler (HTTP %1)").arg(st)
                        : (sub.isEmpty() ? "Claude Code Fehler" : ("Claude Code: " + sub));
                }
                if (turn.error.isEmpty()) turn.error = errMsg;
            } else if (turn.response.isEmpty() && !resStr.isEmpty()) {
                turn.response = resStr;
            }
            if (o.contains("total_cost_usd")) {
                turn.costUsd = o.value("total_cost_usd").toDouble(turn.costUsd);
            }
            if (o.contains("usage")) {
                const auto u = o.value("usage").toObject();
                turn.inputTokens = u.value("input_tokens").toInt(turn.inputTokens);
                turn.outputTokens = u.value("output_tokens").toInt(turn.outputTokens);
                turn.thinkingTokens = u.value("thinking_tokens").toInt(turn.thinkingTokens);
                const int cSum = u.value("cache_creation_input_tokens").toInt(0) + u.value("cache_read_input_tokens").toInt(0);
                if (cSum > 0) turn.cacheTokens = cSum;
            }
        }
    } else if (evName == "error") {
        turn.error = o.value("message").toString(o.value("error").toString("Error"));
    }
}

void ChatPaneWidget::onProcFinished(int exitCode, QProcess::ExitStatus) {
    m_timer->stop();
    if (!m_proc) return;
    const QString stderrTxt = QString::fromUtf8(m_proc->readAllStandardError()).trimmed();
    m_proc->deleteLater();
    m_proc = nullptr;

    if (!turns.isEmpty()) {
        auto &turn = turns.last();
        turn.durationSecs = m_elapsed.elapsed() / 1000.0;
        if (m_aborted) turn.status = "aborted";
        else if (exitCode != 0 && turn.response.isEmpty() && turn.error.isEmpty()) {
            turn.status = "error";
            turn.error = stderrTxt.isEmpty() ? QString("agy exited with code %1").arg(exitCode) : stderrTxt;
        } else {
            turn.status = "done";
        }

        // Automatic quota failover to next available logged-in account
        const QString errLow = (turn.error + " " + stderrTxt + " " + (turn.response.length() < 400 ? turn.response : QString{})).toLower();
        const bool isQuotaErr = !m_aborted &&
            (errLow.contains("quota") || errLow.contains("rate limit") || errLow.contains("limit reached") ||
             errLow.contains("429") || errLow.contains("resource_exhausted") || errLow.contains("exhausted") ||
             errLow.contains("eligibility") || errLow.contains("verify your account") || errLow.contains("not eligible"));
        if (isQuotaErr && m_lastSettings.autoFailover) {
            const bool isClaude = model.toLower().contains("claude");
            const QString targetGroup = isClaude ? "Claude/GPT" : "Gemini";
            const auto allAccs = m_backend->listAccounts();
            for (const auto &cand : allAccs) {
                if (cand.id == accountId || !cand.loggedIn) continue;
                int candPct = 100;
                for (const auto &it : cand.weekly.items) {
                    if (it.group == targetGroup) { candPct = it.percent; break; }
                }
                if (candPct > 0) {
                    const QString retryPrompt = turn.prompt;
                    turns.removeLast();
                    accountId = cand.id;
                    accountName = cand.name;
                    agyConversationId.clear();
                    emit accountChanged(paneId, cand.id);
                    emit statusToastRequested("Auto-Failover → " + cand.name, false);
                    startPrompt(retryPrompt, m_lastSettings);
                    return;
                }
            }
        }
    }

    if (conversationId.isEmpty()) conversationId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    m_backend->saveConversation({conversationId, accountId, accountName, title, cwd, model, effort, mode, QDateTime::currentMSecsSinceEpoch(), turns});

    m_welcomeComposer->setRunning(false);
    m_chatComposer->setRunning(false);
    if (m_renderThrottle) m_renderThrottle->stop();
    renderTurns();
    emit conversationUpdated();
}

void ChatPaneWidget::tickStatus() {
    if (m_liveStatusLbl && !turns.isEmpty()) {
        const auto &t = turns.last();
        m_liveStatusLbl->setText(QString("Working... (esc to interrupt · %1s · ↓ %2 tokens)")
                                     .arg(m_elapsed.elapsed() / 1000)
                                     .arg(fmtTokens(t.outputTokens + t.thinkingTokens)));
    }
}
