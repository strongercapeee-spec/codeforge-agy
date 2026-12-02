#pragma once

#include "backend.hpp"
#include "icons.hpp"
#include "motion.hpp"
#include <QComboBox>
#include <QDialog>
#include <QEasingCurve>
#include <QFileDialog>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <functional>

class OnboardingDialog : public QDialog {
public:
    OnboardingDialog(const AppSettings &settings,
                     CodeForgeBackend *backend,
                     std::function<void()> onAddAccount,
                     QWidget *parent = nullptr)
        : QDialog(parent), m_form(settings), m_backend(backend), m_onAddAccount(std::move(onAddAccount)) {
        setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
        setAttribute(Qt::WA_TranslucentBackground);
        setMinimumSize(540, 470);
        resize(580, 490);

        auto *outer = new QVBoxLayout(this);
        outer->setContentsMargins(16, 16, 16, 16);

        auto *card = new QFrame;
        card->setObjectName("SetupCard");
        card->setStyleSheet(
            "#SetupCard {"
            "  background-color: rgba(20, 20, 25, 0.96);"
            "  border: 1px solid rgba(255, 255, 255, 0.12);"
            "  border-radius: 20px;"
            "}"
        );
        auto *shadow = new QGraphicsDropShadowEffect(card);
        shadow->setBlurRadius(36);
        shadow->setOffset(0, 12);
        shadow->setColor(QColor(0, 0, 0, 180));
        card->setGraphicsEffect(shadow);

        auto *vl = new QVBoxLayout(card);
        vl->setContentsMargins(32, 26, 32, 24);
        vl->setSpacing(16);

        // Top progress stepper
        auto *stepRow = new QHBoxLayout;
        stepRow->setSpacing(6);
        stepRow->addStretch();
        for (int i = 0; i < 4; ++i) {
            auto *pill = new QFrame;
            pill->setFixedHeight(4);
            m_stepPills.append(pill);
            stepRow->addWidget(pill);
        }
        stepRow->addStretch();
        vl->addLayout(stepRow);

        // Animated stacked pages
        m_stack = new QStackedWidget;
        m_stack->setStyleSheet("background: transparent;");
        m_stack->addWidget(buildStepName());
        m_stack->addWidget(buildStepAccounts());
        m_stack->addWidget(buildStepModel());
        m_stack->addWidget(buildStepWorkspace());
        vl->addWidget(m_stack, 1);

        // Bottom navigation
        auto *foot = new QHBoxLayout;
        foot->setSpacing(10);

        GlassButton::Style ghostSt{0.05, 0.11, 0.08, 12, "7px 16px", "#a1a1aa", "#ffffff", 12, 500, false};
        m_backBtn = new GlassButton("Zurueck", ghostSt);
        connect(m_backBtn, &QPushButton::clicked, this, [this]() { goToStep(m_step - 1); });
        foot->addWidget(m_backBtn);

        foot->addStretch();

        auto *skipBtn = new GlassButton("Ueberspringen", ghostSt);
        connect(skipBtn, &QPushButton::clicked, this, [this]() { finishSetup(); });
        foot->addWidget(skipBtn);

        m_nextBtn = new QPushButton("Weiter");
        m_nextBtn->setCursor(Qt::PointingHandCursor);
        m_nextBtn->setStyleSheet(
            "QPushButton { background: #3b82f6; color: #ffffff; border: none; border-radius: 12px; padding: 8px 22px; font-size: 12.5px; font-weight: 600; }"
            "QPushButton:hover { background: #2563eb; }"
        );
        connect(m_nextBtn, &QPushButton::clicked, this, [this]() {
            if (m_step < 3) goToStep(m_step + 1);
            else finishSetup();
        });
        foot->addWidget(m_nextBtn);
        vl->addLayout(foot);

        outer->addWidget(card);
        updateStepUI();
    }

    AppSettings resultSettings() const { return m_form; }

protected:
    void showEvent(QShowEvent *e) override {
        QDialog::showEvent(e);
        setWindowOpacity(0.0);
        auto *anim = new QPropertyAnimation(this, "windowOpacity", this);
        anim->setDuration(200);
        anim->setStartValue(0.0);
        anim->setEndValue(1.0);
        anim->setEasingCurve(QEasingCurve::OutCubic);
        anim->start(QAbstractAnimation::DeleteWhenStopped);
    }

private:
    QWidget *buildStepName() {
        auto *w = new QWidget;
        auto *vl = new QVBoxLayout(w);
        vl->setContentsMargins(0, 10, 0, 10);
        vl->setSpacing(12);
        vl->addStretch();

        vl->addWidget(new AntigravityLogoWidget(54), 0, Qt::AlignCenter);

        auto *title = new QLabel("Wie möchtest du genannt werden?");
        title->setAlignment(Qt::AlignCenter);
        title->setStyleSheet("color: #ffffff; font-size: 20px; font-weight: 600; background: transparent;");
        vl->addWidget(title);

        auto *sub = new QLabel("Dein Name wird für die persönliche Begrüßung im Workspace verwendet.");
        sub->setAlignment(Qt::AlignCenter);
        sub->setWordWrap(true);
        sub->setStyleSheet("color: #71717a; font-size: 12.5px; background: transparent;");
        vl->addWidget(sub);

        auto *nameEdit = new QLineEdit(m_form.username);
        nameEdit->setPlaceholderText("z. B. Paul");
        nameEdit->setAlignment(Qt::AlignCenter);
        nameEdit->setFixedWidth(280);
        nameEdit->setStyleSheet(
            "QLineEdit { background: rgba(255,255,255,0.05); color: #ffffff; border: 1px solid rgba(255,255,255,0.12); "
            "border-radius: 13px; padding: 10px 16px; font-size: 14px; }"
            "QLineEdit:focus { border-color: #3b82f6; background: rgba(59,130,246,0.08); }"
        );
        connect(nameEdit, &QLineEdit::textChanged, this, [this](const QString &t) { m_form.username = t; });
        connect(nameEdit, &QLineEdit::returnPressed, this, [this]() { goToStep(1); });
        vl->addWidget(nameEdit, 0, Qt::AlignCenter);
        vl->addStretch();
        return w;
    }

    QWidget *buildStepAccounts() {
        auto *w = new QWidget;
        auto *vl = new QVBoxLayout(w);
        vl->setContentsMargins(0, 10, 0, 10);
        vl->setSpacing(12);

        auto *title = new QLabel("Accounts verbinden");
        title->setStyleSheet("color: #ffffff; font-size: 19px; font-weight: 600; background: transparent;");
        vl->addWidget(title);

        auto *sub = new QLabel("Füge weitere Google-Accounts hinzu. Wenn dein Quota leer ist, wechselt die App automatisch zum nächsten Account.");
        sub->setWordWrap(true);
        sub->setStyleSheet("color: #71717a; font-size: 12.5px; background: transparent;");
        vl->addWidget(sub);

        auto *card = new QFrame;
        card->setStyleSheet("QFrame { background: rgba(255,255,255,0.035); border: 1px solid rgba(255,255,255,0.08); border-radius: 14px; }");
        auto *cardVl = new QVBoxLayout(card);
        cardVl->setContentsMargins(6, 6, 6, 6);

        auto *sa = new QScrollArea;
        sa->setWidgetResizable(true);
        sa->setFrameShape(QFrame::NoFrame);
        sa->setMinimumHeight(130);
        sa->setMaximumHeight(190);
        sa->setStyleSheet("background: transparent; border: none;");
        auto *listHost = new QWidget;
        listHost->setStyleSheet("background: transparent;");
        m_accListLayout = new QVBoxLayout(listHost);
        m_accListLayout->setContentsMargins(8, 6, 8, 6);
        m_accListLayout->setSpacing(6);
        sa->setWidget(listHost);
        cardVl->addWidget(sa);
        refreshAccountsList();
        vl->addWidget(card);

        GlassButton::Style addSt{0.12, 0.22, 0.20, 12, "9px 16px", "#ffffff", "#ffffff", 12, 600, false};
        auto *addBtn = new GlassButton("  + Weiteren Google-Account hinzufügen", addSt);
        addBtn->setIcon(svgIcon("folder-plus", "#ffffff", 14));
        addBtn->setIconSize(QSize(14, 14));
        connect(addBtn, &QPushButton::clicked, this, [this]() {
            if (m_onAddAccount) m_onAddAccount();
            refreshAccountsList();
        });
        vl->addWidget(addBtn, 0, Qt::AlignLeft);
        vl->addStretch();
        return w;
    }

    QWidget *buildStepModel() {
        auto *w = new QWidget;
        auto *vl = new QVBoxLayout(w);
        vl->setContentsMargins(0, 10, 0, 10);
        vl->setSpacing(14);

        auto *title = new QLabel("Standard-Modell & Modus");
        title->setStyleSheet("color: #ffffff; font-size: 19px; font-weight: 600; background: transparent;");
        vl->addWidget(title);

        auto *sub = new QLabel("Wähle dein bevorzugtes Modell und den Berechtigungsmodus für neue Chats.");
        sub->setWordWrap(true);
        sub->setStyleSheet("color: #71717a; font-size: 12.5px; background: transparent;");
        vl->addWidget(sub);

        auto *card = new QFrame;
        card->setStyleSheet("QFrame { background: rgba(255,255,255,0.035); border: 1px solid rgba(255,255,255,0.08); border-radius: 14px; }");
        auto *cl = new QVBoxLayout(card);
        cl->setContentsMargins(16, 14, 16, 14);
        cl->setSpacing(12);

        auto *mCombo = new QComboBox;
        mCombo->setStyleSheet("QComboBox { background: rgba(255,255,255,0.07); color: #ffffff; border: 1px solid rgba(255,255,255,0.10); border-radius: 11px; padding: 7px 14px; font-size: 12.5px; }");
        for (const auto &m : m_backend->fallbackModels()) mCombo->addItem(m.label, m.id);
        mCombo->setCurrentIndex(qMax(0, mCombo->findData(m_form.defaultModel)));
        connect(mCombo, &QComboBox::currentIndexChanged, this, [this, mCombo]() { m_form.defaultModel = mCombo->currentData().toString(); });
        cl->addWidget(new QLabel("Standard-Modell:"));
        cl->addWidget(mCombo);

        auto *pCombo = new QComboBox;
        pCombo->setStyleSheet("QComboBox { background: rgba(255,255,255,0.07); color: #ffffff; border: 1px solid rgba(255,255,255,0.10); border-radius: 11px; padding: 7px 14px; font-size: 12.5px; }");
        for (const auto &p : QVector<QPair<QString, QString>>{{"accept-edits", "Default"}, {"auto", "Turbo"}, {"plan", "Plan"}, {"bypass", "Bypass"}}) {
            pCombo->addItem(p.second, p.first);
        }
        pCombo->setCurrentIndex(qMax(0, pCombo->findData(m_form.defaultMode)));
        connect(pCombo, &QComboBox::currentIndexChanged, this, [this, pCombo]() { m_form.defaultMode = pCombo->currentData().toString(); });
        cl->addWidget(new QLabel("Berechtigungsmodus:"));
        cl->addWidget(pCombo);

        vl->addWidget(card);
        vl->addStretch();
        return w;
    }

    QWidget *buildStepWorkspace() {
        auto *w = new QWidget;
        auto *vl = new QVBoxLayout(w);
        vl->setContentsMargins(0, 10, 0, 10);
        vl->setSpacing(14);

        auto *title = new QLabel("Standard-Arbeitsverzeichnis");
        title->setStyleSheet("color: #ffffff; font-size: 19px; font-weight: 600; background: transparent;");
        vl->addWidget(title);

        auto *sub = new QLabel("Lege deinen Standard-Projektordner fest. Alles ist bereit zum Loslegen.");
        sub->setWordWrap(true);
        sub->setStyleSheet("color: #71717a; font-size: 12.5px; background: transparent;");
        vl->addWidget(sub);

        auto *card = new QFrame;
        card->setStyleSheet("QFrame { background: rgba(255,255,255,0.035); border: 1px solid rgba(255,255,255,0.08); border-radius: 14px; }");
        auto *hl = new QHBoxLayout(card);
        hl->setContentsMargins(16, 14, 16, 14);
        m_cwdLbl = new QLabel(m_form.defaultCwd);
        m_cwdLbl->setStyleSheet("color: #e4e4e7; font-family: monospace; font-size: 12px; background: transparent; border: none;");
        hl->addWidget(m_cwdLbl, 1);

        GlassButton::Style chooseSt{0.07, 0.14, 0.10, 10, "6px 14px", "#ffffff", "#ffffff", 12, 500, false};
        auto *chooseBtn = new GlassButton("Ordner wählen", chooseSt);
        connect(chooseBtn, &QPushButton::clicked, this, [this]() {
            const QString d = QFileDialog::getExistingDirectory(this, "Standard-Projektordner", m_form.defaultCwd);
            if (!d.isEmpty()) { m_form.defaultCwd = d; m_cwdLbl->setText(d); }
        });
        hl->addWidget(chooseBtn);
        vl->addWidget(card);
        vl->addStretch();
        return w;
    }

    void refreshAccountsList() {
        if (!m_accListLayout) return;
        while (QLayoutItem *it = m_accListLayout->takeAt(0)) {
            if (auto *w = it->widget()) {
                w->hide();
                w->setParent(nullptr);
                w->deleteLater();
            }
            delete it;
        }
        const auto accs = m_backend->listAccounts();
        for (const auto &a : accs) {
            auto *row = new QWidget;
            row->setStyleSheet("background: transparent;");
            auto *hl = new QHBoxLayout(row);
            hl->setContentsMargins(4, 3, 4, 3);
            auto *nl = new QLabel(a.name);
            nl->setStyleSheet("color: #e4e4e7; font-size: 12.5px; font-weight: 500; background: transparent;");
            hl->addWidget(nl, 1);
            auto *st = new QLabel(a.loggedIn ? "Connected" : "Offline");
            st->setStyleSheet(QString("background: %1; color: %2; border-radius: 9px; padding: 2px 9px; font-size: 11px;")
                                  .arg(a.loggedIn ? "rgba(16,185,129,0.16)" : "rgba(113,113,122,0.22)", a.loggedIn ? "#34d399" : "#a1a1aa"));
            hl->addWidget(st);
            m_accListLayout->addWidget(row);
        }
        m_accListLayout->addStretch();
    }

    void goToStep(int next) {
        next = qBound(0, next, 3);
        if (next == m_step) return;
        m_step = next;
        m_stack->setCurrentIndex(m_step);
        QWidget *cur = m_stack->currentWidget();
        smoothFadeIn(cur, 200, 0.0);
        updateStepUI();
    }

    void updateStepUI() {
        for (int i = 0; i < m_stepPills.size(); ++i) {
            const bool active = (i == m_step);
            const bool done = (i < m_step);
            m_stepPills[i]->setFixedWidth(active ? 28 : 16);
            m_stepPills[i]->setStyleSheet(QString("background-color: %1; border-radius: 2px;")
                                              .arg(active ? "#3b82f6" : done ? "rgba(59,130,246,0.45)" : "rgba(255,255,255,0.14)"));
        }
        m_backBtn->setVisible(m_step > 0);
        m_nextBtn->setText(m_step == 3 ? "Fertig & Starten" : "Weiter");
    }

    void finishSetup() {
        m_form.setupCompleted = true;
        accept();
    }

    AppSettings m_form;
    CodeForgeBackend *m_backend;
    std::function<void()> m_onAddAccount;
    int m_step = 0;
    QStackedWidget *m_stack;
    QVector<QFrame *> m_stepPills;
    GlassButton *m_backBtn;
    QPushButton *m_nextBtn;
    QVBoxLayout *m_accListLayout = nullptr;
    QLabel *m_cwdLbl = nullptr;
};
