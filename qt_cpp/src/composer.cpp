#include "composer.hpp"

#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QPixmap>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>
#include <QVBoxLayout>

ComposerTextEdit::ComposerTextEdit(QWidget *parent) : QTextEdit(parent) {
    setAcceptRichText(false);
    setPlaceholderText("Ask anything, @ to mention, / for actions");
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setFixedHeight(28);
    setStyleSheet("QTextEdit { background: transparent; color: #f4f4f5; border: none; font-size: 13.5px; padding: 2px 0; }");
    connect(document(), &QTextDocument::contentsChanged, this, &ComposerTextEdit::adjustHeight);
}

void ComposerTextEdit::adjustHeight() {
    const int docH = qRound(document()->size().height()) + 6;
    setVerticalScrollBarPolicy(docH > 136 ? Qt::ScrollBarAsNeeded : Qt::ScrollBarAlwaysOff);
    setFixedHeight(qBound(28, docH, 136));
}

void ComposerTextEdit::keyPressEvent(QKeyEvent *e) {
    if (e->matches(QKeySequence::Paste)) {
        if (const QMimeData *mime = QApplication::clipboard()->mimeData()) {
            if (mime->hasImage() || mime->hasUrls()) {
                insertFromMimeData(mime);
                return;
            }
        }
    }
    if (e->key() == Qt::Key_Tab && (e->modifiers() & Qt::ShiftModifier)) {
        emit cycleModeRequested();
        return;
    }
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) {
        const bool shift = e->modifiers() & Qt::ShiftModifier;
        const bool ctrl = e->modifiers() & Qt::ControlModifier;
        if ((sendWithCtrl && ctrl) || (!sendWithCtrl && !shift)) {
            emit submitRequested();
            return;
        }
    }
    QTextEdit::keyPressEvent(e);
}

bool ComposerTextEdit::canInsertFromMimeData(const QMimeData *source) const {
    if (source && (source->hasImage() || source->hasUrls())) return true;
    return QTextEdit::canInsertFromMimeData(source);
}

void ComposerTextEdit::insertFromMimeData(const QMimeData *source) {
    if (!source) return;
    if (source->hasImage()) {
        const QImage img = qvariant_cast<QImage>(source->imageData());
        if (!img.isNull()) {
            const QString dirPath = QDir::homePath() + "/.codeforge/pasted_images";
            QDir().mkpath(dirPath);
            const QString fname = QString("paste_%1_%2.png")
                .arg(QDateTime::currentMSecsSinceEpoch())
                .arg(QUuid::createUuid().toString(QUuid::WithoutBraces).left(6));
            const QString outPath = dirPath + "/" + fname;
            if (img.save(outPath, "PNG")) {
                emit imagePasted(outPath);
                return;
            }
        }
    }
    if (source->hasUrls()) {
        bool handledImg = false;
        static const QStringList imgExts = {"png", "jpg", "jpeg", "webp", "gif", "bmp"};
        for (const QUrl &u : source->urls()) {
            if (u.isLocalFile()) {
                const QString lp = u.toLocalFile();
                if (imgExts.contains(QFileInfo(lp).suffix().toLower())) {
                    emit imagePasted(lp);
                    handledImg = true;
                }
            }
        }
        if (handledImg) return;
    }
    QTextEdit::insertFromMimeData(source);
}

static void setPillText(GlassButton *b, const QString &text, const QString &leftIcon = {}, const QString &color = "#a1a1aa") {
    b->setText(text);
    // Use clean spacing without broken Unicode triangles; attach right-side chevron via layout or clean text
    for (auto *ch : b->findChildren<QLabel *>("PillChevron")) ch->deleteLater();
    if (!leftIcon.isEmpty()) {
        b->setIcon(svgIcon(leftIcon, color, 13));
        b->setIconSize(QSize(13, 13));
    }
    auto *hl = qobject_cast<QHBoxLayout *>(b->layout());
    if (!hl) {
        hl = new QHBoxLayout(b);
        hl->setContentsMargins(0, 0, 6, 0);
        hl->addStretch();
    }
    auto *chev = new QLabel(b);
    chev->setObjectName("PillChevron");
    chev->setPixmap(svgPixmap("chevron-down", "#71717a", 12));
    chev->setAttribute(Qt::WA_TransparentForMouseEvents);
    chev->setStyleSheet("background: transparent; border: none;");
    hl->addWidget(chev);
}

static GlassButton *makePill(const QString &text, const QString &icon = {}, const QString &color = "#a1a1aa") {
    GlassButton::Style st;
    st.idleAlpha = 0.0;
    st.hoverAlpha = 0.075;
    st.radius = 8;
    st.padding = "3px 22px 3px 8px";
    st.textColor = color;
    st.hoverTextColor = "#f4f4f5";
    st.fontSize = 12;
    st.fontWeight = 400;
    auto *b = new GlassButton(text, st);
    setPillText(b, text, icon, color);
    return b;
}

ComposerCard::ComposerCard(QWidget *parent) : QFrame(parent) {
    setMinimumWidth(280);
    setMaximumWidth(660);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setObjectName("ComposerOuter");
    setStyleSheet(
        "#ComposerOuter {"
        "  background-color: rgba(25, 25, 30, 0.88);"
        "  border: 1px solid rgba(255, 255, 255, 0.10);"
        "  border-radius: 18px;"
        "}"
    );

    auto *shadow = new QGraphicsDropShadowEffect(this);
    shadow->setBlurRadius(30);
    shadow->setOffset(0, 10);
    shadow->setColor(QColor(0, 0, 0, 145));
    setGraphicsEffect(shadow);

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(6, 5, 6, 6);
    outer->setSpacing(4);

    auto *topRow = new QHBoxLayout;
    topRow->setContentsMargins(8, 1, 8, 1);
    topRow->setSpacing(8);

    m_accountBtn = makePill("This Computer", "monitor");
    connect(m_accountBtn, &QPushButton::clicked, this, &ComposerCard::showAccountMenu);
    topRow->addWidget(m_accountBtn);

    m_cwdBtn = makePill("No Project");
    connect(m_cwdBtn, &QPushButton::clicked, this, &ComposerCard::pickCwd);
    topRow->addWidget(m_cwdBtn);

    topRow->addStretch();

    m_effortBtn = makePill("Medium");
    connect(m_effortBtn, &QPushButton::clicked, this, &ComposerCard::showEffortMenu);
    topRow->addWidget(m_effortBtn);
    outer->addLayout(topRow);

    auto *innerFrame = new QFrame;
    innerFrame->setObjectName("ComposerInner");
    innerFrame->setStyleSheet(
        "#ComposerInner {"
        "  background-color: rgba(34, 34, 40, 0.85);"
        "  border: 1px solid rgba(255, 255, 255, 0.06);"
        "  border-radius: 14px;"
        "}"
    );
    auto *inner = new QVBoxLayout(innerFrame);
    inner->setContentsMargins(14, 9, 10, 9);
    inner->setSpacing(6);

    m_attachStrip = new QWidget;
    m_attachStrip->setStyleSheet("background: transparent; border: none;");
    m_attachLayout = new QHBoxLayout(m_attachStrip);
    m_attachLayout->setContentsMargins(0, 0, 0, 2);
    m_attachLayout->setSpacing(6);
    m_attachStrip->setVisible(false);
    inner->addWidget(m_attachStrip);

    m_editor = new ComposerTextEdit;
    connect(m_editor, &ComposerTextEdit::submitRequested, this, &ComposerCard::onSubmit);
    connect(m_editor, &ComposerTextEdit::cycleModeRequested, this, &ComposerCard::cycleMode);
    connect(m_editor, &ComposerTextEdit::imagePasted, this, &ComposerCard::addAttachedImage);
    connect(m_editor, &QTextEdit::textChanged, this, &ComposerCard::updateSendState);
    inner->addWidget(m_editor);

    auto *bottomRow = new QHBoxLayout;
    bottomRow->setContentsMargins(0, 0, 0, 0);
    bottomRow->setSpacing(4);

    GlassButton::Style iconSt{0.0, 0.09, 0.0, 8, "0px", "#a1a1aa", "#ffffff", 12, 400, false};
    auto *plusBtn = new GlassButton("", iconSt);
    plusBtn->setIcon(svgIcon("plus", "#a1a1aa", 14));
    plusBtn->setIconSize(QSize(14, 14));
    plusBtn->setFixedSize(28, 28);
    plusBtn->setToolTip("Add Context & Actions");
    connect(plusBtn, &QPushButton::clicked, this, &ComposerCard::showPlusMenu);
    bottomRow->addWidget(plusBtn);

    m_modelBtn = makePill("Gemini 4 Hydrogen Medium", {}, "#d4d4d8");
    connect(m_modelBtn, &QPushButton::clicked, this, &ComposerCard::showModelMenu);
    bottomRow->addWidget(m_modelBtn);

    bottomRow->addStretch();

    m_modeBtn = makePill("Default", "shield");
    m_modeBtn->setToolTip("Permission Mode (Shift+Tab)");
    connect(m_modeBtn, &QPushButton::clicked, this, &ComposerCard::showModeMenu);
    bottomRow->addWidget(m_modeBtn);

    m_micBtn = new GlassButton("", iconSt);
    m_micBtn->setIcon(svgIcon("mic", "#71717a", 14));
    m_micBtn->setIconSize(QSize(14, 14));
    m_micBtn->setFixedSize(28, 28);
    m_micBtn->setToolTip("Voice Dictation");
    connect(m_micBtn, &QPushButton::clicked, this, &ComposerCard::toggleMic);
    bottomRow->addWidget(m_micBtn);

    m_sendBtn = new QPushButton;
    m_sendBtn->setFixedSize(28, 28);
    m_sendBtn->setCursor(Qt::PointingHandCursor);
    connect(m_sendBtn, &QPushButton::clicked, this, [this]() {
        if (m_running) emit abortRequested();
        else onSubmit();
    });
    bottomRow->addWidget(m_sendBtn);

    inner->addLayout(bottomRow);
    outer->addWidget(innerFrame);
    updateSendState();
}

void ComposerCard::setAccounts(const QVector<AccountInfo> &accounts, const QString &currentId) {
    m_accounts = accounts;
    m_accountId = currentId;
    QString lbl = "This Computer";
    for (const auto &a : accounts) {
        if (a.id == currentId) {
            const int eff = effectiveAccountQuota(a);
            lbl = eff >= 0 ? QString("%1 · %2%").arg(a.name).arg(eff) : a.name;
            break;
        }
    }
    m_accountBtn->setText(lbl);
}

void ComposerCard::setCwd(const QString &cwd) {
    m_cwd = cwd;
    const QString name = QFileInfo(cwd).fileName();
    m_cwdBtn->setText(name.isEmpty() ? cwd : name);
    m_cwdBtn->setToolTip(cwd);
}

void ComposerCard::setModels(const QVector<AgyModelInfo> &models, const QString &currentModel) {
    m_models = models;
    m_modelId = currentModel;
    QString lbl = currentModel;
    for (const auto &m : models) {
        if (m.id == currentModel) { lbl = m.label; break; }
    }
    m_modelBtn->setText(lbl);
}

void ComposerCard::setEffort(const QString &effort) {
    m_effort = effort;
    QString lbl = "Medium";
    if (effort == "low") lbl = "Low";
    else if (effort == "high") lbl = "High";
    else if (effort == "xhigh") lbl = "XHigh";
    else if (effort == "max") lbl = "Max";
    m_effortBtn->setText(lbl);
}

void ComposerCard::setMode(const QString &mode) {
    m_mode = mode;
    QString lbl = "Default";
    if (mode == "auto") lbl = "Turbo";
    else if (mode == "plan") lbl = "Plan";
    else if (mode == "bypass") lbl = "Bypass";
    m_modeBtn->setText(lbl);
}

void ComposerCard::setSendWithCtrl(bool enabled) { m_editor->sendWithCtrl = enabled; }

void ComposerCard::setRunning(bool running) {
    m_running = running;
    updateSendState();
}

void ComposerCard::focusInput() { m_editor->setFocus(); }

void ComposerCard::updateSendState() {
    if (m_running) {
        m_sendBtn->setEnabled(true);
        m_sendBtn->setIcon(svgIcon("circle-stop", "#ffffff", 13));
        m_sendBtn->setIconSize(QSize(13, 13));
        m_sendBtn->setStyleSheet(
            "QPushButton { background-color: #ef4444; border: none; border-radius: 14px; }"
            "QPushButton:hover { background-color: #dc2626; }"
        );
        return;
    }
    const bool hasText = !m_editor->toPlainText().trimmed().isEmpty() || !m_attachedImages.isEmpty();
    m_sendBtn->setEnabled(hasText);
    m_sendBtn->setIcon(svgIcon("arrow-right", hasText ? "#ffffff" : "#71717a", 14));
    m_sendBtn->setIconSize(QSize(14, 14));
    m_sendBtn->setStyleSheet(hasText
        ? "QPushButton { background-color: #3b82f6; border: none; border-radius: 14px; } QPushButton:hover { background-color: #2563eb; }"
        : "QPushButton { background-color: rgba(255,255,255,0.08); border: none; border-radius: 14px; }");
}

void ComposerCard::addAttachedImage(const QString &filePath) {
    if (filePath.isEmpty() || m_attachedImages.contains(filePath)) return;
    m_attachedImages.append(filePath);
    rebuildAttachments();
    updateSendState();
}

void ComposerCard::rebuildAttachments() {
    while (QLayoutItem *it = m_attachLayout->takeAt(0)) {
        if (it->widget()) it->widget()->deleteLater();
        delete it;
    }
    m_attachStrip->setVisible(!m_attachedImages.isEmpty());
    if (m_attachedImages.isEmpty()) return;

    for (const QString &path : m_attachedImages) {
        auto *chip = new QFrame;
        chip->setStyleSheet(
            "QFrame { background: rgba(255,255,255,0.06); border: 1px solid rgba(255,255,255,0.12); border-radius: 10px; }"
        );
        auto *cl = new QHBoxLayout(chip);
        cl->setContentsMargins(5, 4, 6, 4);
        cl->setSpacing(6);

        auto *thumb = new QLabel;
        thumb->setFixedSize(28, 28);
        thumb->setStyleSheet("border: none; border-radius: 6px; background: rgba(0,0,0,0.3);");
        QPixmap pm(path);
        if (!pm.isNull()) {
            thumb->setPixmap(pm.scaled(28, 28, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
        }
        cl->addWidget(thumb);

        auto *lbl = new QLabel(QFileInfo(path).fileName());
        lbl->setStyleSheet("color: #e4e4e7; font-size: 11.5px; border: none; background: transparent;");
        cl->addWidget(lbl);

        auto *rm = new QPushButton("×");
        rm->setCursor(Qt::PointingHandCursor);
        rm->setFixedSize(18, 18);
        rm->setStyleSheet(
            "QPushButton { background: rgba(255,255,255,0.08); color: #a1a1aa; border: none; border-radius: 9px; font-size: 12px; }"
            "QPushButton:hover { background: rgba(239,68,68,0.35); color: #ffffff; }"
        );
        connect(rm, &QPushButton::clicked, this, [this, path]() {
            m_attachedImages.removeAll(path);
            rebuildAttachments();
            updateSendState();
        });
        cl->addWidget(rm);
        m_attachLayout->addWidget(chip);
    }
    m_attachLayout->addStretch();
}

void ComposerCard::onSubmit() {
    if (m_running) return;
    QString txt = m_editor->toPlainText().trimmed();
    if (txt.isEmpty() && m_attachedImages.isEmpty()) return;
    if (m_attachedImages.isEmpty() && txt.startsWith('/')) {
        const QString cmd = txt.split(' ').first().toLower();
        if (cmd == "/plan") { m_editor->clear(); setMode("plan"); emit modeChanged("plan"); return; }
        if (cmd == "/auto") { m_editor->clear(); setMode("auto"); emit modeChanged("auto"); return; }
        if (cmd == "/default") { m_editor->clear(); setMode("accept-edits"); emit modeChanged("accept-edits"); return; }
        if (cmd == "/bypass") { m_editor->clear(); setMode("bypass"); emit modeChanged("bypass"); return; }
        if (cmd == "/model") { m_editor->clear(); showModelMenu(); return; }
        if (cmd == "/help") { m_editor->clear(); showSlashMenu(); return; }
        if (cmd == "/browser") {
            const QString rest = txt.mid(8).trimmed();
            m_editor->clear();
            emit slashActionRequested(rest.isEmpty() ? "/browser" : ("/browser " + rest));
            return;
        }
        if (QStringList{"/new", "/terminal", "/settings", "/clear", "/usage", "/grid", "/selftest"}.contains(cmd)) {
            m_editor->clear();
            emit slashActionRequested(cmd);
            return;
        }
    }
    if (!m_attachedImages.isEmpty()) {
        QStringList refs;
        for (const QString &p : m_attachedImages) {
            refs << ("@" + p);
        }
        txt = txt.isEmpty() ? refs.join(" ") : (refs.join(" ") + "\n" + txt);
        m_attachedImages.clear();
        rebuildAttachments();
    }
    m_editor->clear();
    updateSendState();
    emit sendRequested(txt);
}

void ComposerCard::cycleMode() {
    const QStringList modes = {"accept-edits", "auto", "plan", "bypass"};
    const int idx = modes.indexOf(m_mode);
    const QString next = modes[(idx + 1) % modes.size()];
    setMode(next);
    emit modeChanged(next);
}

void ComposerCard::pickCwd() {
    const QString dir = QFileDialog::getExistingDirectory(this, "Projektordner waehlen", m_cwd);
    if (!dir.isEmpty()) {
        setCwd(dir);
        emit cwdChanged(dir);
    }
}

void ComposerCard::showAccountMenu() {
    QVector<PopoverItem> items;
    for (const auto &acc : m_accounts) {
        const int eff = effectiveAccountQuota(acc);
        QString sub = acc.email.isEmpty() ? (acc.isMain ? "Main" : "") : acc.email;
        if (acc.loggedIn && eff >= 0) {
            sub = (sub.isEmpty() ? QString() : (sub + " · ")) + QString::number(eff) + "%";
        }
        items.append({acc.name, [this, id = acc.id]() { setAccounts(m_accounts, id); emit accountChanged(id); }, acc.id == m_accountId, sub, "monitor", {}, false});
    }
    auto *pop = new GlassPopover(items, "Account", 240, this);
    pop->popupAt(m_accountBtn, true);
}

void ComposerCard::showModelMenu() {
    QVector<PopoverItem> items;
    QString lastGrp;
    for (const auto &m : m_models) {
        const QString grp = m.group.toUpper();
        if (grp != lastGrp) {
            items.append({"", nullptr, false, "", "", grp, false});
            lastGrp = grp;
        }
        items.append({m.label, [this, id = m.id]() {
            setModels(m_models, id);
            emit modelChanged(id);
            for (const QString &suf : {"low", "medium", "high", "xhigh", "max"}) {
                if (id.endsWith("-" + suf)) {
                    setEffort(suf);
                    emit effortChanged(suf);
                    break;
                }
            }
        }, m.id == m_modelId, m.badge, {}, {}, false});
    }
    items.append({"", nullptr, false, "", "", "", true});
    items.append({"View Usage", [this]() { emit openUsageRequested(); }, false, "›", "gauge", {}, false});
    auto *pop = new GlassPopover(items, "Model", 265, this);
    pop->popupAt(m_modelBtn, true);
}

void ComposerCard::showEffortMenu() {
    const QVector<QPair<QString, QString>> effs = {
        {"low", "Low"}, {"medium", "Medium"}, {"high", "High"}, {"xhigh", "XHigh"}, {"max", "Max"}
    };
    QVector<PopoverItem> items;
    for (const auto &e : effs) {
        items.append({e.second, [this, id = e.first]() {
            setEffort(id);
            emit effortChanged(id);
            // Sync model variant if current model has an effort suffix (e.g. gemini-4-hydrogen-high -> -low)
            for (const QString &suf : {"-low", "-medium", "-high", "-xhigh", "-max"}) {
                if (m_modelId.endsWith(suf)) {
                    const QString base = m_modelId.left(m_modelId.length() - suf.length());
                    const QString candidate = base + "-" + id;
                    for (const auto &m : m_models) {
                        if (m.id == candidate) {
                            setModels(m_models, candidate);
                            emit modelChanged(candidate);
                            break;
                        }
                    }
                    break;
                }
            }
        }, e.first == m_effort, "", "", {}, false});
    }
    auto *pop = new GlassPopover(items, "Reasoning Effort", 180, this);
    pop->popupAt(m_effortBtn, true);
}

void ComposerCard::showModeMenu() {
    const QVector<QPair<QString, QPair<QString, QString>>> modes = {
        {"accept-edits", {"Default", "Ask for edits"}},
        {"auto", {"Turbo", "Fast auto"}},
        {"plan", {"Plan", "Read-only"}},
        {"bypass", {"Bypass", "No prompts"}},
    };
    QVector<PopoverItem> items;
    for (const auto &m : modes) {
        items.append({m.second.first, [this, id = m.first]() { setMode(id); emit modeChanged(id); }, m.first == m_mode, m.second.second, "shield", {}, false});
    }
    auto *pop = new GlassPopover(items, "Permission Mode", 230, this);
    pop->popupAt(m_modeBtn, true);
}

void ComposerCard::showPlusMenu() {
    const QVector<PopoverItem> items = {
        {"Files", [this]() { emit openFileRequested(); }, false, "", "paperclip", {}, false},
        {"Folder", [this]() { pickCwd(); }, false, "", "folder", {}, false},
        {"Actions ( / )", [this]() { showSlashMenu(); }, false, "12", "wrench", {}, false},
        {"Terminal (PTY)", [this]() { emit openTerminalRequested(); }, false, "PTY", "terminal", {}, false},
        {"Browser", [this]() { emit slashActionRequested("/browser"); }, false, "/browser", "globe", {}, false},
        {"", nullptr, false, "", "", "", true},
        {"New Conversation", [this]() { emit slashActionRequested("/new"); }, false, "/new", "plus", {}, false},
        {"View Usage", [this]() { emit slashActionRequested("/usage"); }, false, "/usage", "gauge", {}, false},
        {"Settings", [this]() { emit slashActionRequested("/settings"); }, false, "/settings", "settings", {}, false},
    };
    auto *pop = new GlassPopover(items, "Add Context", 245, this);
    pop->popupAt(this, true);
}

void ComposerCard::showSlashMenu() {
    const QVector<PopoverItem> items = {
        {"/new", [this]() { emit slashActionRequested("/new"); }, false, "New chat", "plus", {}, false},
        {"/clear", [this]() { emit slashActionRequested("/clear"); }, false, "Clear view", "trash", {}, false},
        {"/compact", [this]() { emit sendRequested("/compact"); }, false, "Summarize", "wrench", {}, false},
        {"", nullptr, false, "", "", "", true},
        {"/default", [this]() { setMode("accept-edits"); emit modeChanged("accept-edits"); }, m_mode == "accept-edits", "Default mode", "shield", {}, false},
        {"/auto", [this]() { setMode("auto"); emit modeChanged("auto"); }, m_mode == "auto", "Turbo mode", "shield", {}, false},
        {"/plan", [this]() { setMode("plan"); emit modeChanged("plan"); }, m_mode == "plan", "Plan mode", "shield", {}, false},
        {"/bypass", [this]() { setMode("bypass"); emit modeChanged("bypass"); }, m_mode == "bypass", "Bypass", "shield", {}, false},
        {"", nullptr, false, "", "", "", true},
        {"/model", [this]() { showModelMenu(); }, false, "Select model", "gauge", {}, false},
        {"/usage", [this]() { emit slashActionRequested("/usage"); }, false, "Quotas", "gauge", {}, false},
        {"/terminal", [this]() { emit slashActionRequested("/terminal"); }, false, "Open PTY", "terminal", {}, false},
        {"/browser", [this]() { emit slashActionRequested("/browser"); }, false, "Web Preview", "globe", {}, false},
        {"/selftest", [this]() { emit slashActionRequested("/selftest"); }, false, "Health Check", "shield", {}, false},
        {"/settings", [this]() { emit slashActionRequested("/settings"); }, false, "Preferences", "settings", {}, false},
    };
    auto *pop = new GlassPopover(items, "Slash Commands", 260, this);
    pop->popupAt(this, true);
}

void ComposerCard::toggleMic() {
    if (m_recording) {
        m_recording = false;
        m_micBtn->setIcon(svgIcon("mic", "#71717a", 14));
        if (m_micProc) {
            m_micProc->terminate();
            m_micProc->waitForFinished(1000);
            m_micProc->deleteLater();
            m_micProc = nullptr;
        }
        const QString whisper = QStandardPaths::findExecutable("whisper-cli").isEmpty()
            ? QStandardPaths::findExecutable("whisper")
            : QStandardPaths::findExecutable("whisper-cli");
        if (whisper.isEmpty()) {
            emit statusToastRequested("Audio recorded (/tmp/agy_mic.wav) — install whisper-cli for offline transcription.", false);
            return;
        }
        QProcess wp;
        wp.start(whisper, {"/tmp/agy_mic.wav", "--output_format", "txt"});
        if (wp.waitForFinished(15000)) {
            const QString txt = QString::fromUtf8(wp.readAllStandardOutput()).trimmed();
            if (!txt.isEmpty()) m_editor->insertPlainText(txt + " ");
        }
        return;
    }

    QString recBin;
    for (const QString &cand : {"pw-record", "parecord", "arecord"}) {
        const QString f = QStandardPaths::findExecutable(cand);
        if (!f.isEmpty()) { recBin = f; break; }
    }
    if (recBin.isEmpty()) {
        emit statusToastRequested("No audio recorder (pw-record / parecord / arecord) found.", true);
        return;
    }

    m_recording = true;
    m_micBtn->setIcon(svgIcon("mic", "#ef4444", 14));
    m_micProc = new QProcess(this);
    m_micProc->start(recBin, {"/tmp/agy_mic.wav"});
    emit statusToastRequested("Listening... click microphone again to stop.", false);
}
