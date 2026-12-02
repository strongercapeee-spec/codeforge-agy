#include "sidebar.hpp"

#include <QDateTime>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMap>
#include <QScrollArea>
#include <algorithm>

static QString formatRelShort(qint64 tsMs) {
    if (tsMs <= 0) return {};
    const qint64 diff = qMax<qint64>(0, QDateTime::currentSecsSinceEpoch() - tsMs / 1000);
    if (diff < 60) return QString::number(diff) + "s";
    const qint64 mins = diff / 60;
    if (mins < 60) return QString::number(mins) + "m";
    const qint64 hrs = mins / 60;
    if (hrs < 24) return QString::number(hrs) + "h";
    return QString::number(hrs / 24) + "d";
}

AntigravitySidebar::AntigravitySidebar(QWidget *parent) : QFrame(parent) {
    setFixedWidth(248);
    setObjectName("LeftSidebar");
    setStyleSheet("#LeftSidebar { background-color: #131316; border-right: 1px solid rgba(255,255,255,0.06); }");

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto *topBox = new QWidget;
    topBox->setStyleSheet("background: transparent;");
    auto *tl = new QVBoxLayout(topBox);
    tl->setContentsMargins(10, 10, 10, 4);
    tl->setSpacing(3);

    GlassButton::Style newSt{0.07, 0.14, 0.10, 11, "8px 12px", "#f4f4f5", "#ffffff", 12, 500, true};
    auto *newBtn = new GlassButton("  New Conversation", newSt);
    newBtn->setIcon(svgIcon("plus", "#e4e4e7", 14));
    newBtn->setIconSize(QSize(14, 14));
    connect(newBtn, &QPushButton::clicked, this, &AntigravitySidebar::newConversationRequested);
    tl->addWidget(newBtn);

    GlassButton::Style navSt{0.0, 0.07, 0.0, 10, "6px 10px", "#a1a1aa", "#f4f4f5", 12, 400, true};
    auto *autoBtn = new GlassButton("  Automations", navSt);
    autoBtn->setIcon(svgIcon("clock", "#71717a", 14));
    autoBtn->setIconSize(QSize(14, 14));
    connect(autoBtn, &QPushButton::clicked, this, &AntigravitySidebar::automationsRequested);
    tl->addWidget(autoBtn);

    auto *custBtn = new GlassButton("  Customizations", navSt);
    custBtn->setIcon(svgIcon("briefcase", "#71717a", 14));
    custBtn->setIconSize(QSize(14, 14));
    connect(custBtn, &QPushButton::clicked, this, &AntigravitySidebar::customizationsRequested);
    tl->addWidget(custBtn);
    root->addWidget(topBox);

    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setStyleSheet("background: transparent; border: none;");
    auto *body = new QWidget;
    body->setStyleSheet("background: transparent;");
    m_bodyLayout = new QVBoxLayout(body);
    m_bodyLayout->setContentsMargins(8, 6, 8, 12);
    m_bodyLayout->setSpacing(3);
    GlassButton::Style addAccSt{0.03, 0.08, 0.07, 9, "6px 10px", "#a1a1aa", "#ffffff", 11, 500, true};
    auto *addAccBtn = new GlassButton("  + Add Account", addAccSt);
    addAccBtn->setIcon(svgIcon("folder-plus", "#71717a", 13));
    addAccBtn->setIconSize(QSize(13, 13));
    connect(addAccBtn, &QPushButton::clicked, this, &AntigravitySidebar::addAccountRequested);
    m_bodyLayout->addWidget(addAccBtn);

    m_bodyLayout->addStretch();
    scroll->setWidget(body);
    root->addWidget(scroll, 1);

    auto *footer = new QFrame;
    footer->setStyleSheet("background: #131316; border-top: 1px solid rgba(255,255,255,0.06);");
    auto *fl = new QVBoxLayout(footer);
    fl->setContentsMargins(10, 8, 10, 8);
    fl->setSpacing(6);

    auto *poolCard = new QPushButton;
    poolCard->setCursor(Qt::PointingHandCursor);
    poolCard->setStyleSheet(
        "QPushButton { background: rgba(255,255,255,0.04); border: 1px solid rgba(255,255,255,0.07); border-radius: 10px; padding: 7px 10px; text-align: left; }"
        "QPushButton:hover { background: rgba(59,130,246,0.12); border-color: rgba(59,130,246,0.30); }"
    );
    auto *pcl = new QVBoxLayout(poolCard);
    pcl->setContentsMargins(0, 0, 0, 0);
    pcl->setSpacing(4);
    m_poolBtn = poolCard;
    m_poolSubLbl = new QLabel("Token-Pool: prüfe...");
    m_poolSubLbl->setStyleSheet("color: #e4e4e7; font-size: 11.5px; font-weight: 600; background: transparent; border: none;");
    m_poolBar = new QProgressBar;
    m_poolBar->setRange(0, 100);
    m_poolBar->setValue(0);
    m_poolBar->setTextVisible(false);
    m_poolBar->setFixedHeight(4);
    m_poolBar->setStyleSheet(
        "QProgressBar { background: rgba(255,255,255,0.08); border: none; border-radius: 2px; }"
        "QProgressBar::chunk { background: #3b82f6; border-radius: 2px; }"
    );
    pcl->addWidget(m_poolSubLbl);
    pcl->addWidget(m_poolBar);
    connect(poolCard, &QPushButton::clicked, this, &AntigravitySidebar::customizationsRequested);
    fl->addWidget(poolCard);

    auto *setBtn = new GlassButton("  Settings", navSt);
    setBtn->setIcon(svgIcon("settings", "#71717a", 14));
    setBtn->setIconSize(QSize(14, 14));
    connect(setBtn, &QPushButton::clicked, this, &AntigravitySidebar::settingsRequested);
    fl->addWidget(setBtn);
    root->addWidget(footer);
}

void AntigravitySidebar::refresh(const QVector<AccountInfo> &accounts,
                                 const QVector<ConversationSummary> &conversations,
                                 const QStringList &pinnedIds,
                                 const QString &activeConvId,
                                 int tokensPer100M) {
    if (m_poolSubLbl && m_poolBar) {
        int loggedIn = 0;
        int active = 0;
        int totalPct = 0;
        int checked = 0;
        for (const auto &a : accounts) {
            if (!a.loggedIn) continue;
            ++loggedIn;
            const int eff = effectiveAccountQuota(a);
            if (eff >= 0) {
                ++checked;
                totalPct += eff;
                if (eff > 0) ++active;
            }
        }
        const int avg = checked > 0 ? qRound(static_cast<double>(totalPct) / checked) : 0;
        if (loggedIn == 0) {
            m_poolSubLbl->setText("Noch 0 Token (Kein Account)");
            m_poolBar->setValue(0);
        } else if (checked == 0) {
            m_poolSubLbl->setText(QString("Token-Pool: %1 Acc(s) · Prüfen").arg(loggedIn));
            m_poolBar->setValue(0);
        } else {
            m_poolSubLbl->setText(QString("Noch %1 · %2 (%3/%4)")
                                      .arg(formatApproxTokens(totalPct, tokensPer100M))
                                      .arg(formatApproxAgentLines(totalPct, tokensPer100M))
                                      .arg(active)
                                      .arg(loggedIn));
            m_poolBar->setValue(avg);
        }
    }

    while (QLayoutItem *it = m_bodyLayout->takeAt(0)) {
        if (it->widget()) it->widget()->deleteLater();
        delete it;
    }

    QVector<ConversationSummary> pinned;
    for (const auto &c : conversations) {
        if (pinnedIds.contains(c.conversationId)) pinned.append(c);
    }
    if (!pinned.isEmpty()) {
        auto *hdr = new QLabel("Pinned Conversations");
        hdr->setStyleSheet("color: #71717a; font-size: 11px; font-weight: 500; padding: 6px 8px 2px 8px; background: transparent;");
        m_bodyLayout->addWidget(hdr);
        for (const auto &c : pinned) m_bodyLayout->addWidget(makeConvRow(c, activeConvId, true, 8));
    }

    auto *projHdr = new QWidget;
    projHdr->setStyleSheet("background: transparent;");
    auto *phl = new QHBoxLayout(projHdr);
    phl->setContentsMargins(8, 10, 4, 2);
    phl->setSpacing(2);
    auto *lbl = new QLabel("Projects");
    lbl->setStyleSheet("color: #71717a; font-size: 11px; font-weight: 500; background: transparent;");
    phl->addWidget(lbl);
    phl->addStretch();

    GlassButton::Style icoSt{0.0, 0.08, 0.0, 6, "0px", "#71717a", "#e4e4e7", 12, 400, false};
    auto *filtBtn = new GlassButton("", icoSt);
    filtBtn->setIcon(svgIcon("filter", "#71717a", 13));
    filtBtn->setIconSize(QSize(13, 13));
    filtBtn->setFixedSize(22, 22);
    connect(filtBtn, &QPushButton::clicked, this, &AntigravitySidebar::filterRequested);
    phl->addWidget(filtBtn);

    auto *addBtn = new GlassButton("", icoSt);
    addBtn->setIcon(svgIcon("folder-plus", "#71717a", 13));
    addBtn->setIconSize(QSize(13, 13));
    addBtn->setFixedSize(22, 22);
    addBtn->setToolTip("Add Account / Project");
    connect(addBtn, &QPushButton::clicked, this, &AntigravitySidebar::addAccountRequested);
    phl->addWidget(addBtn);
    m_bodyLayout->addWidget(projHdr);

    // Unified Projects (grouped by workspace folder across all bundled accounts)
    QMap<QString, QVector<ConversationSummary>> byProject;
    for (const auto &c : conversations) {
        const QString proj = c.cwd.isEmpty() ? "Workspace" : QFileInfo(c.cwd).fileName();
        byProject[proj.isEmpty() ? "Workspace" : proj].append(c);
    }

    if (byProject.isEmpty()) {
        auto *emptyLbl = new QLabel("  No conversations yet");
        emptyLbl->setStyleSheet("color: #52525b; font-size: 11.5px; padding: 6px 8px; background: transparent;");
        m_bodyLayout->addWidget(emptyLbl);
    }

    for (auto it = byProject.begin(); it != byProject.end(); ++it) {
        const QString projName = it.key();
        const auto &projConvs = it.value();
        const bool exp = m_expanded.value(projName, true);

        auto *rowW = new QWidget;
        rowW->setStyleSheet("background: transparent;");
        auto *rl = new QHBoxLayout(rowW);
        rl->setContentsMargins(2, 0, 2, 0);
        rl->setSpacing(2);

        GlassButton::Style accSt{0.0, 0.07, 0.0, 9, "5px 8px", "#d4d4d8", "#ffffff", 12, 500, true};
        auto *projBtn = new GlassButton("  " + projName, accSt);
        projBtn->setIcon(svgIcon(exp ? "folder-open" : "folder", "#71717a", 14));
        projBtn->setIconSize(QSize(14, 14));
        connect(projBtn, &QPushButton::clicked, this, [this, projName, accounts, conversations, pinnedIds, activeConvId]() {
            m_expanded[projName] = !m_expanded.value(projName, true);
            refresh(accounts, conversations, pinnedIds, activeConvId);
        });
        rl->addWidget(projBtn, 1);

        auto *plusB = new GlassButton("", icoSt);
        plusB->setIcon(svgIcon("plus", "#71717a", 12));
        plusB->setIconSize(QSize(12, 12));
        plusB->setFixedSize(22, 22);
        connect(plusB, &QPushButton::clicked, this, [this]() { emit newConversationRequested(); });
        rl->addWidget(plusB);
        m_bodyLayout->addWidget(rowW);

        if (exp && !projConvs.isEmpty()) {
            const bool showAll = m_showAll.value(projName, false);
            const int count = showAll ? projConvs.size() : qMin(5, projConvs.size());
            for (int i = 0; i < count; ++i) {
                m_bodyLayout->addWidget(makeConvRow(projConvs[i], activeConvId, pinnedIds.contains(projConvs[i].conversationId), 16));
            }
            if (projConvs.size() > 5) {
                GlassButton::Style moreSt{0.0, 0.05, 0.0, 8, "2px 8px 4px 24px", "#71717a", "#d4d4d8", 11, 400, true};
                auto *moreBtn = new GlassButton(showAll ? "Show less" : QString("See all (%1)").arg(projConvs.size()), moreSt);
                connect(moreBtn, &QPushButton::clicked, this, [this, projName, accounts, conversations, pinnedIds, activeConvId]() {
                    m_showAll[projName] = !m_showAll.value(projName, false);
                    refresh(accounts, conversations, pinnedIds, activeConvId);
                });
                m_bodyLayout->addWidget(moreBtn);
            }
        }
    }

    GlassButton::Style addAccSt{0.04, 0.10, 0.08, 10, "6px 10px", "#a1a1aa", "#ffffff", 11, 500, true};
    auto *addAccBtn = new GlassButton("  Add Account", addAccSt);
    addAccBtn->setIcon(svgIcon("folder-plus", "#71717a", 13));
    addAccBtn->setIconSize(QSize(13, 13));
    connect(addAccBtn, &QPushButton::clicked, this, &AntigravitySidebar::addAccountRequested);
    m_bodyLayout->addWidget(addAccBtn);

    m_bodyLayout->addStretch();
}

QWidget *AntigravitySidebar::makeConvRow(const ConversationSummary &conv, const QString &activeConvId, bool pinned, int indent) {
    auto *w = new QFrame;
    const bool active = (conv.conversationId == activeConvId);
    w->setObjectName("ConvRow");
    w->setStyleSheet(QString(
        "#ConvRow { background: %1; border-radius: 8px; }"
        "#ConvRow:hover { background: rgba(255,255,255,0.06); }"
    ).arg(active ? "rgba(255,255,255,0.08)" : "transparent"));

    auto *hl = new QHBoxLayout(w);
    hl->setContentsMargins(indent, 3, 6, 3);
    hl->setSpacing(5);

    const QString title = conv.title.length() <= 23 ? conv.title : conv.title.left(22) + "…";
    auto *btn = new QPushButton(title);
    btn->setCursor(Qt::PointingHandCursor);
    btn->setToolTip(conv.title);
    btn->setStyleSheet(QString(
        "QPushButton { background: transparent; color: %1; border: none; text-align: left; font-size: 12px; padding: 2px 0; }"
        "QPushButton:hover { color: #ffffff; }"
    ).arg(active ? "#ffffff" : "#a1a1aa"));
    connect(btn, &QPushButton::clicked, this, [this, aid = conv.accountId, cid = conv.conversationId]() {
        emit openConversationRequested(aid, cid);
    });
    btn->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(btn, &QWidget::customContextMenuRequested, this, [this, aid = conv.accountId, cid = conv.conversationId, pinned, btn](const QPoint &) {
        const QVector<PopoverItem> items = {
            {pinned ? "Unpin Conversation" : "Pin Conversation", [this, cid]() { emit togglePinRequested(cid); }, false, "", "", {}, false},
            {"", nullptr, false, "", "", "", true},
            {"Delete Conversation", [this, aid, cid]() { emit deleteConversationRequested(aid, cid); }, false, "", "trash", {}, false},
        };
        auto *pop = new GlassPopover(items, {}, 190, this);
        pop->popupAt(btn, false);
    });
    hl->addWidget(btn, 1);

    const QString rel = formatRelShort(conv.updatedAt);
    if (!rel.isEmpty()) {
        auto *tl = new QLabel(rel);
        tl->setStyleSheet("color: #71717a; font-size: 11px; background: transparent;");
        hl->addWidget(tl);
    }

    if (active || pinned) {
        auto *dot = new QFrame;
        dot->setFixedSize(6, 6);
        dot->setStyleSheet("background-color: #3b82f6; border-radius: 3px;");
        hl->addWidget(dot);
    }

    GlassButton::Style delSt{0.0, 0.14, 0.0, 5, "0px", "#71717a", "#fca5a5", 11, 400, false};
    auto *delB = new GlassButton("", delSt);
    delB->setIcon(svgIcon("trash", "#71717a", 11));
    delB->setIconSize(QSize(11, 11));
    delB->setFixedSize(18, 18);
    delB->setToolTip("Delete Conversation");
    connect(delB, &QPushButton::clicked, this, [this, aid = conv.accountId, cid = conv.conversationId]() {
        emit deleteConversationRequested(aid, cid);
    });
    hl->addWidget(delB);

    return w;
}
