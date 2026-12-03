#include "settings_dialog.hpp"

#include "icons.hpp"
#include <QComboBox>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMetaObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QScrollArea>
#include <QTimer>
#include <QUrl>
#include <thread>

static QScrollArea *wrapScroll(QWidget *inner) {
    auto *sa = new QScrollArea;
    sa->setWidgetResizable(true);
    sa->setFrameShape(QFrame::NoFrame);
    sa->setStyleSheet("background: #101014; border: none;");
    sa->setWidget(inner);
    return sa;
}

static QPair<QFrame *, QVBoxLayout *> makeCardGroup() {
    auto *card = new QFrame;
    card->setStyleSheet(
        "QFrame { background-color: rgba(255, 255, 255, 0.032); border: 1px solid rgba(255, 255, 255, 0.08); border-radius: 16px; }"
    );
    auto *vl = new QVBoxLayout(card);
    vl->setContentsMargins(0, 0, 0, 0);
    vl->setSpacing(0);
    return {card, vl};
}

static QFrame *makeRow(const QString &title, const QString &desc, QWidget *right, bool divider = true) {
    auto *row = new QFrame;
    row->setStyleSheet(QString("QFrame { background: transparent; border: none; %1 }")
                           .arg(divider ? "border-bottom: 1px solid rgba(255,255,255,0.06);" : ""));
    auto *hl = new QHBoxLayout(row);
    hl->setContentsMargins(18, 14, 18, 14);
    hl->setSpacing(18);

    auto *left = new QVBoxLayout;
    left->setSpacing(3);
    auto *tl = new QLabel(title);
    tl->setStyleSheet("color: #f4f4f5; font-size: 13px; font-weight: 500; border: none; background: transparent;");
    left->addWidget(tl);
    if (!desc.isEmpty()) {
        auto *dl = new QLabel(desc);
        dl->setWordWrap(true);
        dl->setStyleSheet("color: #71717a; font-size: 11.5px; border: none; background: transparent;");
        left->addWidget(dl);
    }
    hl->addLayout(left, 1);
    if (right) hl->addWidget(right);
    return row;
}

static GlassButton *makeGlassPill(const QString &txt, bool primary = false) {
    GlassButton::Style st;
    st.idleAlpha = primary ? 0.16 : 0.055;
    st.hoverAlpha = primary ? 0.24 : 0.11;
    st.borderAlpha = primary ? 0.22 : 0.09;
    st.radius = 12;
    st.padding = "6px 14px";
    st.textColor = primary ? "#ffffff" : "#e4e4e7";
    st.hoverTextColor = "#ffffff";
    st.fontSize = 12;
    st.fontWeight = 500;
    return new GlassButton(txt, st);
}

AntigravitySettingsDialog::AntigravitySettingsDialog(const AppSettings &settings,
                                                     const AgyDiscovery &agy,
                                                     const QVector<AccountInfo> &accounts,
                                                     const QVector<AgyModelInfo> &models,
                                                     CodeForgeBackend *backend,
                                                     QWidget *parent)
    : QWidget(parent),
      m_form(settings),
      m_agy(agy),
      m_accounts(accounts),
      m_models(models),
      m_backend(backend) {
    setStyleSheet("background-color: #101014;");

    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Left glass sidebar
    auto *sidebar = new QFrame;
    sidebar->setFixedWidth(226);
    sidebar->setStyleSheet("QFrame { background-color: #141418; border-right: 1px solid rgba(255,255,255,0.06); }");
    auto *sl = new QVBoxLayout(sidebar);
    sl->setContentsMargins(12, 18, 12, 14);
    sl->setSpacing(3);

    auto *hdr = new QLabel("Settings");
    hdr->setStyleSheet("color: #71717a; font-size: 11px; font-weight: 600; letter-spacing: 0.4px; padding: 2px 10px 8px 10px; border: none;");
    sl->addWidget(hdr);

    const QVector<QPair<QString, QString>> navs = {
        {"general", "General"},
        {"appearance", "Appearance"},
        {"notifications", "Notifications"},
        {"models", "Models & Usage"},
        {"accounts", "Accounts"},
        {"shortcuts", "Shortcuts"},
        {"application", "Application"},
    };
    for (const auto &n : navs) {
        auto *b = new QPushButton(n.second);
        b->setCursor(Qt::PointingHandCursor);
        connect(b, &QPushButton::clicked, this, [this, k = n.first]() { selectSection(k); });
        m_navBtns[n.first] = b;
        sl->addWidget(b);
    }

    sl->addStretch();

    auto *prof = new QFrame;
    prof->setStyleSheet("QFrame { background: rgba(255,255,255,0.03); border: 1px solid rgba(255,255,255,0.06); border-radius: 12px; }");
    auto *pl = new QHBoxLayout(prof);
    pl->setContentsMargins(10, 8, 10, 8);
    pl->setSpacing(10);
    const QString disp = m_form.username.trimmed().isEmpty() ? "User" : m_form.username.trimmed();
    QString email = QString("%1 account(s)").arg(m_accounts.size());
    for (const auto &a : m_accounts) { if (!a.email.isEmpty()) { email = a.email; break; } }

    auto *av = new QLabel(disp.left(1).toUpper());
    av->setFixedSize(28, 28);
    av->setAlignment(Qt::AlignCenter);
    av->setStyleSheet("background-color: #d9481f; color: #ffffff; border-radius: 14px; font-size: 12px; font-weight: 600; border: none;");
    pl->addWidget(av);
    auto *mvl = new QVBoxLayout;
    mvl->setSpacing(1);
    auto *nl = new QLabel(disp);
    nl->setStyleSheet("color: #f4f4f5; font-size: 12.5px; font-weight: 500; border: none; background: transparent;");
    auto *el = new QLabel(email);
    el->setStyleSheet("color: #71717a; font-size: 11px; border: none; background: transparent;");
    mvl->addWidget(nl);
    mvl->addWidget(el);
    pl->addLayout(mvl, 1);
    sl->addWidget(prof);
    root->addWidget(sidebar);

    auto *right = new QWidget;
    right->setStyleSheet("background-color: #101014;");
    auto *rl = new QVBoxLayout(right);
    rl->setContentsMargins(0, 0, 0, 0);
    rl->setSpacing(0);

    m_stack = new QStackedWidget;
    m_stack->addWidget(buildGeneralPage());
    m_stack->addWidget(buildAppearancePage());
    m_stack->addWidget(buildNotificationsPage());
    m_stack->addWidget(buildModelsPage());
    m_stack->addWidget(buildAccountsPage());
    m_stack->addWidget(buildShortcutsPage());
    m_stack->addWidget(buildApplicationPage());
    rl->addWidget(m_stack, 1);

    auto *footer = new QFrame;
    footer->setStyleSheet("QFrame { background: rgba(20,20,24,0.85); border-top: 1px solid rgba(255,255,255,0.06); }");
    auto *fl = new QHBoxLayout(footer);
    fl->setContentsMargins(36, 12, 36, 12);
    fl->setSpacing(10);
    fl->addStretch();
    auto *cancelBtn = makeGlassPill("Zurück zum Chat");
    connect(cancelBtn, &QPushButton::clicked, this, &AntigravitySettingsDialog::closeRequested);
    fl->addWidget(cancelBtn);

    auto *saveBtn = new QPushButton("Save Changes");
    saveBtn->setCursor(Qt::PointingHandCursor);
    saveBtn->setStyleSheet(
        "QPushButton { background: #3b82f6; color: #ffffff; border: none; border-radius: 12px; padding: 7px 20px; font-size: 12px; font-weight: 600; }"
        "QPushButton:hover { background: #2563eb; }"
    );
    connect(saveBtn, &QPushButton::clicked, this, [this]() {
        emit settingsSaved(m_form);
        emit closeRequested();
    });
    fl->addWidget(saveBtn);
    rl->addWidget(footer);

    root->addWidget(right, 1);
    m_toast = new GlassToast(this);
    selectSection("general");
}

void AntigravitySettingsDialog::setAccounts(const QVector<AccountInfo> &accounts) {
    m_accounts = accounts;
    rebuildAccountsList();
    rebuildUsageSummary();
}

void AntigravitySettingsDialog::selectSection(const QString &key) {
    const QHash<QString, int> idxMap{
        {"general", 0}, {"appearance", 1}, {"notifications", 2},
        {"models", 3}, {"accounts", 4}, {"shortcuts", 5}, {"application", 6}
    };
    m_stack->setCurrentIndex(idxMap.value(key, 0));
    if (key == "models") {
        bool anyStale = false;
        for (const auto &a : m_accounts) {
            if (a.loggedIn && a.weekly.needsRefresh) { anyStale = true; break; }
        }
        if (anyStale && !m_usageChecking) {
            QTimer::singleShot(80, this, &AntigravitySettingsDialog::checkAllAccountsUsage);
        }
    }
    for (auto it = m_navBtns.begin(); it != m_navBtns.end(); ++it) {
        const bool active = (it.key() == key);
        it.value()->setStyleSheet(QString(
            "QPushButton { background: %1; color: %2; border: 1px solid %3; border-radius: 10px; padding: 7px 12px; text-align: left; font-size: 13px; font-weight: %4; }"
            "QPushButton:hover { background: rgba(255,255,255,0.06); color: #ffffff; }"
        ).arg(active ? "rgba(255,255,255,0.09)" : "transparent",
              active ? "#ffffff" : "#a1a1aa",
              active ? "rgba(255,255,255,0.09)" : "transparent")
             .arg(active ? 500 : 400));
    }
}

QWidget *AntigravitySettingsDialog::buildGeneralPage() {
    auto *page = new QWidget;
    auto *vl = new QVBoxLayout(page);
    vl->setContentsMargins(40, 32, 40, 32);
    vl->setSpacing(20);

    auto *t = new QLabel("General");
    t->setStyleSheet("color: #ffffff; font-size: 20px; font-weight: 600;");
    auto *sub = new QLabel("Configure agent execution, working directories, and permissions.");
    sub->setStyleSheet("color: #71717a; font-size: 12.5px;");
    vl->addWidget(t);
    vl->addWidget(sub);

    auto *ilLbl = new QLabel("Interface Layout");
    ilLbl->setStyleSheet("color: #e4e4e7; font-size: 12.5px; font-weight: 600;");
    vl->addWidget(ilLbl);

    auto *cardsRow = new QHBoxLayout;
    cardsRow->setSpacing(14);
    auto updateCards = [this](const QString &sel) {
        m_form.interfaceLayout = sel;
        for (auto it = m_layoutCards.begin(); it != m_layoutCards.end(); ++it) {
            const bool active = (it.key() == sel);
            it.value()->setStyleSheet(QString(
                "QPushButton { background: %1; color: #e4e4e7; border: 1px solid %2; border-radius: 16px; padding: 16px; text-align: left; font-size: 12.5px; }"
            ).arg(active ? "rgba(59,130,246,0.14)" : "rgba(255,255,255,0.032)",
                  active ? "rgba(59,130,246,0.55)" : "rgba(255,255,255,0.08)"));
        }
    };
    for (const auto &p : QVector<QPair<QString, QString>>{
             {"knowledge", "Knowledge Work\n\nSimplified interface for research, writing, and everyday tasks."},
             {"engineering", "Software Engineering\n\nFull interface for coding, developer tools, and managing agents."},
         }) {
        auto *c = new QPushButton(p.second);
        c->setCursor(Qt::PointingHandCursor);
        connect(c, &QPushButton::clicked, this, [updateCards, k = p.first]() { updateCards(k); });
        m_layoutCards[p.first] = c;
        cardsRow->addWidget(c, 1);
    }
    updateCards(m_form.interfaceLayout);
    vl->addLayout(cardsRow);

    auto [gpCard, gpVl] = makeCardGroup();
    auto *permCombo = new QComboBox;
    permCombo->setStyleSheet("QComboBox { background: rgba(255,255,255,0.06); color: #e4e4e7; border: 1px solid rgba(255,255,255,0.09); border-radius: 12px; padding: 6px 14px; font-size: 12px; }");
    for (const auto &m : QVector<QPair<QString, QString>>{{"accept-edits", "Default"}, {"auto", "Turbo"}, {"plan", "Plan"}, {"bypass", "Bypass"}}) {
        permCombo->addItem(m.second, m.first);
    }
    permCombo->setCurrentIndex(qMax(0, permCombo->findData(m_form.defaultMode)));
    connect(permCombo, &QComboBox::currentIndexChanged, this, [this, permCombo]() { m_form.defaultMode = permCombo->currentData().toString(); });
    gpVl->addWidget(makeRow("Permission preset", "Controls the actions the agent can take.", permCombo));

    auto *bypassSw = new ToggleSwitch(m_form.dangerousSkipPermissions);
    connect(bypassSw, &QAbstractButton::toggled, this, [this](bool on) { m_form.dangerousSkipPermissions = on; });
    gpVl->addWidget(makeRow("Terminal permission bypass", "Start interactive terminals with --dangerously-skip-permissions.", bypassSw));

    auto *cwdBtn = makeGlassPill("Choose...");
    connect(cwdBtn, &QPushButton::clicked, this, [this]() {
        const QString d = QFileDialog::getExistingDirectory(this, "Default Working Directory", m_form.defaultCwd);
        if (!d.isEmpty()) m_form.defaultCwd = d;
    });
    gpVl->addWidget(makeRow("Default working directory", m_form.defaultCwd, cwdBtn, false));
    vl->addWidget(gpCard);

    auto [profCard, profVl] = makeCardGroup();
    auto *nameEdit = new QLineEdit(m_form.username);
    nameEdit->setFixedWidth(190);
    nameEdit->setStyleSheet("QLineEdit { background: rgba(0,0,0,0.35); color: #f4f4f5; border: 1px solid rgba(255,255,255,0.10); border-radius: 11px; padding: 6px 12px; font-size: 12px; } QLineEdit:focus { border-color: #3b82f6; }");
    connect(nameEdit, &QLineEdit::textChanged, this, [this](const QString &txt) { m_form.username = txt; });
    profVl->addWidget(makeRow("Display name", "Shown in the welcome greeting.", nameEdit));

    auto *agyBtn = makeGlassPill("Browse...");
    connect(agyBtn, &QPushButton::clicked, this, [this]() {
        const QString f = QFileDialog::getOpenFileName(this, "Select agy binary", m_form.agyPath);
        if (!f.isEmpty()) m_form.agyPath = f;
    });
    profVl->addWidget(makeRow("agy CLI binary", m_agy.found ? (m_agy.path + " (" + m_agy.source + ")") : "Not found", agyBtn));

    auto *browserSw = new ToggleSwitch(m_form.browserEnabled);
    connect(browserSw, &QAbstractButton::toggled, this, [this](bool on) { m_form.browserEnabled = on; });
    profVl->addWidget(makeRow("Built-in Browser & /browser", "Enable live HTTP preview pane, URL bar, and agent /browser actions.", browserSw));

    auto *selfTestSw = new ToggleSwitch(m_form.selfTestEnabled);
    connect(selfTestSw, &QAbstractButton::toggled, this, [this](bool on) { m_form.selfTestEnabled = on; });
    auto *selfTestControls = new QWidget;
    auto *stHl = new QHBoxLayout(selfTestControls);
    stHl->setContentsMargins(0, 0, 0, 0);
    stHl->setSpacing(10);
    auto *runCheckBtn = makeGlassPill("Run Check");
    connect(runCheckBtn, &QPushButton::clicked, this, [this]() {
        const auto disc = m_backend->discoverAgy(m_form.agyPath);
        const bool okDir = QFileInfo(m_backend->codeforgeHome()).isWritable();
        const int accs = m_accounts.size();
        if (okDir && disc.found && accs > 0) {
            if (m_toast) m_toast->showMessage(QString("Self-Test OK · agy (%1) · %2 Account(s)").arg(disc.source).arg(accs));
        } else {
            QStringList errs;
            if (!okDir) errs << "~/.codeforge nicht beschreibbar";
            if (!disc.found) errs << "agy CLI fehlt";
            if (accs == 0) errs << "kein Account";
            if (m_toast) m_toast->showMessage("Self-Test: " + errs.join(", "), true);
        }
    });
    stHl->addWidget(runCheckBtn);
    stHl->addWidget(selfTestSw);
    profVl->addWidget(makeRow("Automatic Self-Tests", "Run startup & runtime health checks (data dir, agy CLI, accounts).", selfTestControls, false));

    vl->addWidget(profCard);

    auto [ccCard, ccVl] = makeCardGroup();

    auto *apiWrap = new QWidget;
    apiWrap->setStyleSheet("background: transparent; border: none;");
    auto *awl = new QHBoxLayout(apiWrap);
    awl->setContentsMargins(0, 0, 0, 0);
    awl->setSpacing(6);
    auto *apiEdit = new QLineEdit(m_form.anthropicApiKey);
    apiEdit->setEchoMode(QLineEdit::Password);
    apiEdit->setPlaceholderText("sk-ant-...");
    apiEdit->setFixedWidth(210);
    apiEdit->setStyleSheet("QLineEdit { background: rgba(0,0,0,0.35); color: #f4f4f5; border: 1px solid rgba(255,255,255,0.10); border-radius: 11px; padding: 6px 12px; font-size: 12px; } QLineEdit:focus { border-color: #3b82f6; }");
    connect(apiEdit, &QLineEdit::textChanged, this, [this](const QString &txt) { m_form.anthropicApiKey = txt.trimmed(); });
    auto *eyeBtn = makeGlassPill("Show");
    connect(eyeBtn, &QPushButton::clicked, this, [apiEdit, eyeBtn]() {
        const bool hidden = apiEdit->echoMode() == QLineEdit::Password;
        apiEdit->setEchoMode(hidden ? QLineEdit::Normal : QLineEdit::Password);
        eyeBtn->setText(hidden ? "Hide" : "Show");
    });
    awl->addWidget(apiEdit);
    awl->addWidget(eyeBtn);
    ccVl->addWidget(makeRow("Anthropic API Key", "Für Claude Code Modelle (z. B. sk-ant-api... oder sk-ant-fai-...).", apiWrap));

    auto *baseEdit = new QLineEdit(m_form.anthropicBaseUrl);
    baseEdit->setPlaceholderText("https://api.anthropic.com (leer = Standard)");
    baseEdit->setFixedWidth(260);
    baseEdit->setStyleSheet("QLineEdit { background: rgba(0,0,0,0.35); color: #f4f4f5; border: 1px solid rgba(255,255,255,0.10); border-radius: 11px; padding: 6px 12px; font-size: 12px; } QLineEdit:focus { border-color: #3b82f6; }");
    connect(baseEdit, &QLineEdit::textChanged, this, [this](const QString &txt) { m_form.anthropicBaseUrl = txt.trimmed(); });
    ccVl->addWidget(makeRow("Anthropic Base URL (optional)", "Bei sk-ant-fai- automatisch https://api.fableaiapi.com (sonst api.anthropic.com).", baseEdit));

    const auto cDisc = m_backend->discoverClaude(m_form.claudePath);
    auto *cWrap = new QWidget;
    cWrap->setStyleSheet("background: transparent; border: none;");
    auto *cwl = new QHBoxLayout(cWrap);
    cwl->setContentsMargins(0, 0, 0, 0);
    cwl->setSpacing(6);
    auto *cCheckBtn = makeGlassPill("Key testen");
    auto *nam = new QNetworkAccessManager(this);
    connect(cCheckBtn, &QPushButton::clicked, this, [this, cCheckBtn, nam]() {
        const auto d = m_backend->discoverClaude(m_form.claudePath);
        QString key = m_form.anthropicApiKey.trimmed();
        if (key.isEmpty()) key = qEnvironmentVariable("ANTHROPIC_AUTH_TOKEN").trimmed();
        if (key.isEmpty()) key = qEnvironmentVariable("ANTHROPIC_API_KEY").trimmed();
        if (key.isEmpty()) {
            if (m_toast) m_toast->showMessage("Bitte zuerst einen Anthropic API Key eingeben.", true);
            return;
        }
        cCheckBtn->setEnabled(false);
        cCheckBtn->setText("Teste...");

        QString base = m_form.anthropicBaseUrl.trimmed();
        if (base.isEmpty()) base = qEnvironmentVariable("ANTHROPIC_BASE_URL").trimmed();
        if (base.isEmpty()) {
            base = key.startsWith("sk-ant-fai-") ? "https://api.fableaiapi.com" : "https://api.anthropic.com";
        }
        while (base.endsWith('/')) base.chop(1);

        QNetworkRequest req(QUrl(base + "/v1/models"));
        req.setRawHeader("x-api-key", key.toUtf8());
        req.setRawHeader("Authorization", ("Bearer " + key).toUtf8());
        req.setRawHeader("anthropic-version", "2023-06-01");
        QNetworkReply *reply = nam->get(req);

        QPointer<AntigravitySettingsDialog> self(this);
        QPointer<QPushButton> safeBtn(cCheckBtn);
        connect(reply, &QNetworkReply::finished, this, [self, safeBtn, reply, cliOk = d.found]() {
            const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const auto err = reply->error();
            const QString errStr = reply->errorString();
            reply->deleteLater();
            if (!self) return;
            if (safeBtn) {
                safeBtn->setEnabled(true);
                safeBtn->setText("Key testen");
            }
            if (code == 200) {
                if (self->m_toast) {
                    self->m_toast->showMessage(cliOk
                        ? "API Key gültig ✓ · Claude CLI bereit"
                        : "API Key gültig ✓ (claude CLI nicht gefunden)", !cliOk);
                }
            } else if (code == 401 || code == 403) {
                if (self->m_toast) self->m_toast->showMessage(QString("API Key ungültig (HTTP %1)").arg(code), true);
            } else {
                const QString msg = (code > 0)
                    ? QString("API-Test HTTP %1: %2").arg(code).arg(errStr)
                    : QString("API-Test fehlgeschlagen: %1").arg(err == QNetworkReply::NoError ? "Unbekannt" : errStr);
                if (self->m_toast) self->m_toast->showMessage(msg, true);
            }
        });
    });
    auto *cBrowseBtn = makeGlassPill("Browse...");
    connect(cBrowseBtn, &QPushButton::clicked, this, [this]() {
        const QString f = QFileDialog::getOpenFileName(this, "Select claude binary", m_form.claudePath);
        if (!f.isEmpty()) m_form.claudePath = f;
    });
    cwl->addWidget(cCheckBtn);
    cwl->addWidget(cBrowseBtn);
    ccVl->addWidget(makeRow("Claude Code CLI", cDisc.found ? (cDisc.path + " (" + cDisc.source + ")") : "Not found", cWrap, false));
    vl->addWidget(ccCard);

    vl->addStretch();
    return wrapScroll(page);
}

QWidget *AntigravitySettingsDialog::buildModelsPage() {
    auto *page = new QWidget;
    auto *vl = new QVBoxLayout(page);
    vl->setContentsMargins(40, 32, 40, 32);
    vl->setSpacing(20);

    auto *top = new QHBoxLayout;
    auto *titleBox = new QVBoxLayout;
    titleBox->setSpacing(4);
    auto *t = new QLabel("Models & Usage");
    t->setStyleSheet("color: #ffffff; font-size: 20px; font-weight: 600;");
    auto *sub = new QLabel("Gesamt-Quota über alle Accounts, Reset-Zeiten und Standardmodell.");
    sub->setStyleSheet("color: #71717a; font-size: 12.5px;");
    titleBox->addWidget(t);
    titleBox->addWidget(sub);
    top->addLayout(titleBox);
    top->addStretch();

    m_usageCheckBtn = makeGlassPill("Alle Accounts prüfen");
    connect(m_usageCheckBtn, &QPushButton::clicked, this, &AntigravitySettingsDialog::checkAllAccountsUsage);
    top->addWidget(m_usageCheckBtn);
    vl->addLayout(top);

    auto [credCard, credVl] = makeCardGroup();
    auto *overSw = new ToggleSwitch(m_form.aiCreditOverages);
    connect(overSw, &QAbstractButton::toggled, this, [this](bool on) { m_form.aiCreditOverages = on; });
    credVl->addWidget(makeRow("Enable AI credit overages", "Use AI credits once model quota is exhausted.", overSw, false));
    vl->addWidget(credCard);

    auto [sumCard, sumVl] = makeCardGroup();
    m_usageSummaryLayout = sumVl;
    rebuildUsageSummary();
    vl->addWidget(sumCard);

    auto [qCard, qVl] = makeCardGroup();
    auto *mCombo = new QComboBox;
    mCombo->setStyleSheet("QComboBox { background: rgba(255,255,255,0.06); color: #e4e4e7; border: 1px solid rgba(255,255,255,0.09); border-radius: 12px; padding: 6px 14px; font-size: 12px; }");
    for (const auto &m : m_models) mCombo->addItem(m.label, m.id);
    mCombo->setCurrentIndex(qMax(0, mCombo->findData(m_form.defaultModel)));
    connect(mCombo, &QComboBox::currentIndexChanged, this, [this, mCombo]() { m_form.defaultModel = mCombo->currentData().toString(); });
    qVl->addWidget(makeRow("Default Model", "Model selected for new conversations.", mCombo));

    auto *tokCombo = new QComboBox;
    tokCombo->setStyleSheet("QComboBox { background: rgba(255,255,255,0.06); color: #e4e4e7; border: 1px solid rgba(255,255,255,0.09); border-radius: 12px; padding: 6px 14px; font-size: 12px; }");
    for (const int mVal : {1, 3, 5, 10, 25, 50}) {
        tokCombo->addItem(QString("%1M Token / 100% Account").arg(mVal), mVal);
    }
    tokCombo->setCurrentIndex(qMax(0, tokCombo->findData(m_form.estTokensPerAccountM)));
    connect(tokCombo, &QComboBox::currentIndexChanged, this, [this, tokCombo]() {
        m_form.estTokensPerAccountM = tokCombo->currentData().toInt();
        rebuildUsageSummary();
    });
    qVl->addWidget(makeRow("Token-Schätzung pro Account", "Basis für „Noch insgesamt ca. XM Token“ (Google liefert nur %).", tokCombo, false));
    vl->addWidget(qCard);
    vl->addStretch();
    return wrapScroll(page);
}

void AntigravitySettingsDialog::rebuildUsageSummary() {
    if (!m_usageSummaryLayout) return;
    while (QLayoutItem *it = m_usageSummaryLayout->takeAt(0)) {
        if (it->widget()) it->widget()->deleteLater();
        delete it;
    }

    int loggedInCount = 0;
    int activeGemini = 0;
    int sumEffective = 0;
    int sumWeekly = 0;
    int sum5h = 0;
    int count5h = 0;
    int sumClaude = 0;
    int countClaude = 0;
    QString nextWeeklyReset;
    QString next5hReset;

    for (const auto &acc : m_accounts) {
        if (!acc.loggedIn) continue;
        ++loggedInCount;
        const int eff = effectiveAccountQuota(acc);
        if (eff >= 0) {
            sumEffective += eff;
            if (eff > 0) ++activeGemini;
        }
        if (acc.weekly.fiveHourPercent >= 0) {
            sum5h += acc.weekly.fiveHourPercent;
            ++count5h;
            if (!acc.weekly.fiveHourReset.isEmpty() && (next5hReset.isEmpty() || acc.weekly.fiveHourReset < next5hReset)) {
                next5hReset = acc.weekly.fiveHourReset;
            }
        }
        for (const auto &it : acc.weekly.items) {
            if (it.group == "Gemini") {
                sumWeekly += it.percent;
            } else if (it.group == "Claude/GPT") {
                sumClaude += it.percent;
                ++countClaude;
            }
            if (!it.resetsAt.isEmpty() && (nextWeeklyReset.isEmpty() || it.resetsAt < nextWeeklyReset)) {
                nextWeeklyReset = it.resetsAt;
            }
        }
    }

    const int avgEff = loggedInCount > 0 ? qRound(static_cast<double>(sumEffective) / loggedInCount) : 0;
    auto *poolWrap = new QWidget;
    poolWrap->setStyleSheet("background: transparent; border: none;");
    auto *pwl = new QHBoxLayout(poolWrap);
    pwl->setContentsMargins(0, 0, 0, 0);
    pwl->setSpacing(10);
    auto *totLbl = new QLabel(loggedInCount > 0
        ? QString("Noch %1 (%2)")
              .arg(formatApproxTokens(sumEffective, m_form.estTokensPerAccountM))
              .arg(formatApproxAgentLines(sumEffective, m_form.estTokensPerAccountM))
        : "Kein Login");
    totLbl->setStyleSheet("color: #f4f4f5; font-size: 13px; font-weight: 600; border: none;");
    pwl->addWidget(totLbl);
    pwl->addWidget(new CircularProgressRing(avgEff, 24));

    QStringList poolParts;
    if (loggedInCount > 0) {
        poolParts << QString("%1/%2 Accounts aktiv").arg(activeGemini).arg(loggedInCount);
        poolParts << "inkl. Agent-Kontext, Tools & Thinking";
        poolParts << QString("Weekly: %1%").arg(sumWeekly);
        if (count5h > 0) poolParts << QString("5h-Limit: %1%").arg(sum5h);
        if (!next5hReset.isEmpty()) poolParts << ("5h Reset: " + next5hReset);
        if (!nextWeeklyReset.isEmpty()) poolParts << ("Weekly Reset: " + nextWeeklyReset);
    } else {
        poolParts << "Bitte mindestens einen Google-Account einloggen.";
    }
    m_usageSummaryLayout->addWidget(makeRow("Verfügbares Token-Budget (Alle Accounts)", poolParts.join(" · "), poolWrap, countClaude > 0 || !m_accounts.isEmpty()));

    if (countClaude > 0) {
        const int avgClaude = qRound(static_cast<double>(sumClaude) / countClaude);
        auto *cw = new QWidget;
        cw->setStyleSheet("background: transparent; border: none;");
        auto *cwl = new QHBoxLayout(cw);
        cwl->setContentsMargins(0, 0, 0, 0);
        cwl->setSpacing(10);
        auto *clbl = new QLabel(QString("%1% gesamt (Ø %2%)").arg(sumClaude).arg(avgClaude));
        clbl->setStyleSheet("color: #f4f4f5; font-size: 13px; font-weight: 600; border: none;");
        cwl->addWidget(clbl);
        cwl->addWidget(new CircularProgressRing(avgClaude, 24));
        m_usageSummaryLayout->addWidget(makeRow("Gesamt-Quota (Claude / GPT)", QString("Über %1 Account(s) summiert").arg(countClaude), cw, !m_accounts.isEmpty()));
    }

    for (int i = 0; i < m_accounts.size(); ++i) {
        const auto &acc = m_accounts[i];
        int gPct = -1;
        QString resetTxt;
        for (const auto &it : acc.weekly.items) {
            if (it.group == "Gemini") {
                gPct = it.percent;
                resetTxt = it.resetsAt;
                break;
            }
        }
        QString desc;
        if (!acc.loggedIn) {
            desc = "Nicht eingeloggt";
        } else if (gPct < 0 && acc.weekly.fiveHourPercent < 0) {
            desc = acc.weekly.resetLabel.isEmpty() ? "Noch nicht geprüft" : acc.weekly.resetLabel;
        } else {
            QStringList parts;
            if (gPct >= 0) {
                parts << (gPct == 0 ? "Weekly: 0% (Leer)" : QString("Weekly: %1%").arg(gPct));
            }
            if (acc.weekly.fiveHourPercent >= 0) {
                parts << QString("5h: %1%").arg(acc.weekly.fiveHourPercent);
            }
            if (!acc.weekly.fiveHourReset.isEmpty()) parts << ("5h-Reset: " + acc.weekly.fiveHourReset);
            if (!resetTxt.isEmpty()) parts << ("Weekly-Reset: " + resetTxt);
            desc = parts.join(" · ");
        }
        if (!acc.email.isEmpty()) desc = acc.email + " · " + desc;

        const int effPct = effectiveAccountQuota(acc);
        auto *rw = new QWidget;
        rw->setStyleSheet("background: transparent; border: none;");
        auto *rhl = new QHBoxLayout(rw);
        rhl->setContentsMargins(0, 0, 0, 0);
        rhl->setSpacing(8);
        auto *pl = new QLabel(!acc.loggedIn ? "—" : (effPct < 0 ? "?" : QString("%1 · %2").arg(formatApproxTokens(effPct, m_form.estTokensPerAccountM)).arg(formatApproxAgentLines(effPct, m_form.estTokensPerAccountM))));
        pl->setStyleSheet(QString("color: %1; font-size: 12.5px; font-weight: 600; border: none;")
                              .arg(effPct == 0 ? "#fca5a5" : "#e4e4e7"));
        rhl->addWidget(pl);
        rhl->addWidget(new CircularProgressRing(qMax(0, effPct), 20));
        m_usageSummaryLayout->addWidget(makeRow(acc.name, desc, rw, i < m_accounts.size() - 1));
    }
}

void AntigravitySettingsDialog::checkAllAccountsUsage() {
    if (m_usageChecking) return;
    m_usageChecking = true;
    if (m_usageCheckBtn) {
        m_usageCheckBtn->setEnabled(false);
        m_usageCheckBtn->setText("Prüfe Accounts...");
    }

    QPointer<AntigravitySettingsDialog> self(this);
    CodeForgeBackend *backend = m_backend;
    AppSettings form = m_form;
    QVector<AccountInfo> accs = m_accounts;

    std::thread([self, backend, form, accs]() {
        for (const auto &acc : accs) {
            if (!acc.loggedIn) continue;
            backend->refreshWeeklyFor(acc.id, form);
        }
        if (!self) return;
        QMetaObject::invokeMethod(self, [self, backend]() {
            if (!self) return;
            self->m_usageChecking = false;
            if (self->m_usageCheckBtn) {
                self->m_usageCheckBtn->setEnabled(true);
                self->m_usageCheckBtn->setText("Alle Accounts prüfen");
            }
            self->setAccounts(backend->listAccounts());
            emit self->accountsChanged();
            if (self->m_toast) self->m_toast->showMessage("Alle Accounts geprüft & zusammengerechnet");
        }, Qt::QueuedConnection);
    }).detach();
}

QWidget *AntigravitySettingsDialog::buildAccountsPage() {
    auto *page = new QWidget;
    auto *vl = new QVBoxLayout(page);
    vl->setContentsMargins(40, 32, 40, 32);
    vl->setSpacing(20);

    auto *top = new QHBoxLayout;
    auto *t = new QLabel("Accounts & Weekly Quotas");
    t->setStyleSheet("color: #ffffff; font-size: 20px; font-weight: 600;");
    top->addWidget(t);
    top->addStretch();

    auto *addBtn = new QPushButton("+ Add Account");
    addBtn->setCursor(Qt::PointingHandCursor);
    addBtn->setStyleSheet(
        "QPushButton { background: #3b82f6; color: #ffffff; border: none; border-radius: 12px; padding: 6px 16px; font-size: 12px; font-weight: 600; }"
        "QPushButton:hover { background: #2563eb; }"
    );
    connect(addBtn, &QPushButton::clicked, this, [this]() {
        emit addAccountRequested();
        setAccounts(m_backend->listAccounts());
    });
    top->addWidget(addBtn);

    auto *ref = makeGlassPill("Refresh");
    connect(ref, &QPushButton::clicked, this, [this]() {
        emit refreshWeeklyRequested();
        setAccounts(m_backend->listAccounts());
        if (m_toast) m_toast->showMessage("Weekly limits refreshed");
    });
    top->addWidget(ref);
    vl->addLayout(top);

    auto [card, cvl] = makeCardGroup();
    m_accountsListLayout = cvl;
    rebuildAccountsList();
    vl->addWidget(card);

    auto [foCard, foVl] = makeCardGroup();
    auto *foSw = new ToggleSwitch(m_form.autoFailover);
    connect(foSw, &QAbstractButton::toggled, this, [this](bool on) { m_form.autoFailover = on; });
    foVl->addWidget(makeRow("Automatic Quota Failover", "Automatically switch to the next logged-in account when quota is exhausted.", foSw, false));
    vl->addWidget(foCard);
    vl->addStretch();
    return wrapScroll(page);
}

QWidget *AntigravitySettingsDialog::buildAppearancePage() {
    auto *page = new QWidget;
    auto *vl = new QVBoxLayout(page);
    vl->setContentsMargins(40, 32, 40, 32);
    vl->setSpacing(20);
    auto *t = new QLabel("Appearance");
    t->setStyleSheet("color: #ffffff; font-size: 20px; font-weight: 600;");
    auto *sub = new QLabel("Customize visual density, glass effects, and metrics.");
    sub->setStyleSheet("color: #71717a; font-size: 12.5px;");
    vl->addWidget(t);
    vl->addWidget(sub);

    auto [card, cvl] = makeCardGroup();
    auto *tokSw = new ToggleSwitch(m_form.showTokenMetrics);
    connect(tokSw, &QAbstractButton::toggled, this, [this](bool on) { m_form.showTokenMetrics = on; });
    cvl->addWidget(makeRow("Show token & timing metrics", "Display response duration and token counts under assistant replies.", tokSw));

    auto *sendKeyCombo = new QComboBox;
    sendKeyCombo->setStyleSheet("QComboBox { background: rgba(255,255,255,0.06); color: #e4e4e7; border: 1px solid rgba(255,255,255,0.09); border-radius: 12px; padding: 6px 14px; font-size: 12px; }");
    sendKeyCombo->addItem("Enter", "enter");
    sendKeyCombo->addItem("Ctrl + Enter", "ctrl+enter");
    sendKeyCombo->setCurrentIndex(qMax(0, sendKeyCombo->findData(m_form.sendKey)));
    connect(sendKeyCombo, &QComboBox::currentIndexChanged, this, [this, sendKeyCombo]() { m_form.sendKey = sendKeyCombo->currentData().toString(); });
    cvl->addWidget(makeRow("Send message shortcut", "Choose which key sends messages in the composer.", sendKeyCombo, false));
    vl->addWidget(card);
    vl->addStretch();
    return wrapScroll(page);
}

QWidget *AntigravitySettingsDialog::buildNotificationsPage() {
    auto *page = new QWidget;
    auto *vl = new QVBoxLayout(page);
    vl->setContentsMargins(40, 32, 40, 32);
    vl->setSpacing(20);
    auto *t = new QLabel("Notifications");
    t->setStyleSheet("color: #ffffff; font-size: 20px; font-weight: 600;");
    auto *sub = new QLabel("Control completion alerts and feedback.");
    sub->setStyleSheet("color: #71717a; font-size: 12.5px;");
    vl->addWidget(t);
    vl->addWidget(sub);

    auto [card, cvl] = makeCardGroup();
    auto *notSw = new ToggleSwitch(m_form.notifyOnFinish);
    connect(notSw, &QAbstractButton::toggled, this, [this](bool on) { m_form.notifyOnFinish = on; });
    cvl->addWidget(makeRow("Agent completion alerts", "Show subtle status notification when a long turn finishes.", notSw, false));
    vl->addWidget(card);
    vl->addStretch();
    return wrapScroll(page);
}

void AntigravitySettingsDialog::rebuildAccountsList() {
    if (!m_accountsListLayout) return;
    while (QLayoutItem *it = m_accountsListLayout->takeAt(0)) {
        if (it->widget()) it->widget()->deleteLater();
        delete it;
    }
    for (int i = 0; i < m_accounts.size(); ++i) {
        const auto &acc = m_accounts[i];
        auto *rightW = new QWidget;
        rightW->setStyleSheet("background: transparent; border: none;");
        auto *rhl = new QHBoxLayout(rightW);
        rhl->setContentsMargins(0, 0, 0, 0);
        rhl->setSpacing(8);

        auto *badge = new QLabel(acc.loggedIn ? "Connected" : "Offline");
        badge->setStyleSheet(QString("background: %1; color: %2; border-radius: 10px; padding: 3px 10px; font-size: 11px; border: none;")
                                 .arg(acc.loggedIn ? "rgba(16,185,129,0.16)" : "rgba(113,113,122,0.22)", acc.loggedIn ? "#34d399" : "#a1a1aa"));
        rhl->addWidget(badge);

        if (!acc.loggedIn) {
            auto *loginB = makeGlassPill("Login", true);
            connect(loginB, &QPushButton::clicked, this, [this, id = acc.id]() {
                emit loginAccountRequested(id);
                setAccounts(m_backend->listAccounts());
            });
            rhl->addWidget(loginB);
        }

        if (!acc.isMain) {
            auto *delB = new QPushButton("Delete");
            delB->setCursor(Qt::PointingHandCursor);
            delB->setProperty("confirming", false);
            delB->setStyleSheet(
                "QPushButton { background: rgba(239,68,68,0.12); color: #fca5a5; border: 1px solid rgba(239,68,68,0.25); border-radius: 12px; padding: 5px 13px; font-size: 12px; }"
                "QPushButton:hover { background: rgba(239,68,68,0.22); }"
            );
            connect(delB, &QPushButton::clicked, this, [this, delB, id = acc.id, name = acc.name]() {
                if (!delB->property("confirming").toBool()) {
                    delB->setProperty("confirming", true);
                    delB->setText("Confirm?");
                    delB->setStyleSheet(
                        "QPushButton { background: #ef4444; color: #ffffff; border: none; border-radius: 12px; padding: 5px 13px; font-size: 12px; font-weight: 600; }"
                    );
                    QPointer<QPushButton> safeBtn(delB);
                    QTimer::singleShot(3000, this, [safeBtn]() {
                        if (!safeBtn) return;
                        safeBtn->setProperty("confirming", false);
                        safeBtn->setText("Delete");
                        safeBtn->setStyleSheet(
                            "QPushButton { background: rgba(239,68,68,0.12); color: #fca5a5; border: 1px solid rgba(239,68,68,0.25); border-radius: 12px; padding: 5px 13px; font-size: 12px; }"
                        );
                    });
                    return;
                }
                m_backend->deleteAccount(id);
                setAccounts(m_backend->listAccounts());
                emit accountsChanged();
                if (m_toast) m_toast->showMessage("Removed " + name);
            });
            rhl->addWidget(delB);
        }

        m_accountsListLayout->addWidget(
            makeRow(acc.name, acc.email.isEmpty() ? (acc.isMain ? "Main profile" : "Not logged in") : acc.email, rightW, i < m_accounts.size() - 1)
        );
    }
}

QWidget *AntigravitySettingsDialog::buildShortcutsPage() {
    auto *page = new QWidget;
    auto *vl = new QVBoxLayout(page);
    vl->setContentsMargins(40, 32, 40, 32);
    vl->setSpacing(20);
    auto *t = new QLabel("Shortcuts");
    t->setStyleSheet("color: #ffffff; font-size: 20px; font-weight: 600;");
    vl->addWidget(t);
    auto [card, cvl] = makeCardGroup();
    const QVector<QPair<QString, QString>> list = {
        {"New Conversation", "Ctrl + N"}, {"Toggle Sidebar", "Ctrl + B"}, {"Search History", "Ctrl + K"},
        {"Cycle Permission Mode", "Shift + Tab"}, {"Open Settings", "Ctrl + ,"}, {"Abort Turn", "Esc"}
    };
    for (int i = 0; i < list.size(); ++i) {
        auto *k = new QLabel(list[i].second);
        k->setStyleSheet("background: rgba(255,255,255,0.06); color: #e4e4e7; border: 1px solid rgba(255,255,255,0.09); border-radius: 9px; padding: 4px 10px; font-family: monospace; font-size: 11px;");
        cvl->addWidget(makeRow(list[i].first, "", k, i < list.size() - 1));
    }
    vl->addWidget(card);
    vl->addStretch();
    return wrapScroll(page);
}

QWidget *AntigravitySettingsDialog::buildApplicationPage() {
    auto *page = new QWidget;
    auto *vl = new QVBoxLayout(page);
    vl->setContentsMargins(40, 32, 40, 32);
    vl->setSpacing(20);
    auto *t = new QLabel("Application");
    t->setStyleSheet("color: #ffffff; font-size: 20px; font-weight: 600;");
    vl->addWidget(t);
    auto [card, cvl] = makeCardGroup();
    cvl->addWidget(makeRow("Platform", m_agy.platform, new QLabel(m_agy.source)));
    cvl->addWidget(makeRow("Accounts directory", m_backend->accountsRoot(), new QLabel("")));
    cvl->addWidget(makeRow("Weekly cache", m_backend->weeklyCacheDir(), new QLabel(""), false));
    vl->addWidget(card);
    vl->addStretch();
    return wrapScroll(page);
}
