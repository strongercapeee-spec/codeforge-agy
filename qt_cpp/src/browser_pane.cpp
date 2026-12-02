#include "browser_pane.hpp"

#include "motion.hpp"
#include <QDesktopServices>
#include <QFrame>
#include <QHBoxLayout>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QVBoxLayout>

BrowserPaneWidget::BrowserPaneWidget(QWidget *parent) : QWidget(parent) {
    m_nam = new QNetworkAccessManager(this);

    auto *vl = new QVBoxLayout(this);
    vl->setContentsMargins(0, 0, 0, 0);
    vl->setSpacing(0);

    auto *hdr = new QFrame;
    hdr->setFixedHeight(48);
    hdr->setStyleSheet("QFrame { background: rgba(20,20,24,0.88); border-bottom: 1px solid rgba(255,255,255,0.06); }");
    auto *hl = new QHBoxLayout(hdr);
    hl->setContentsMargins(12, 6, 12, 6);
    hl->setSpacing(6);

    auto makeNavBtn = [](const QString &txt, const QString &tip) {
        auto *b = new QPushButton(txt);
        b->setToolTip(tip);
        b->setCursor(Qt::PointingHandCursor);
        b->setFixedSize(28, 28);
        b->setStyleSheet(
            "QPushButton { background: rgba(255,255,255,0.05); color: #d4d4d8; border: 1px solid rgba(255,255,255,0.08); border-radius: 9px; font-size: 13px; }"
            "QPushButton:hover { background: rgba(255,255,255,0.12); color: #ffffff; }"
            "QPushButton:disabled { color: #52525b; background: transparent; border-color: transparent; }"
        );
        return b;
    };

    m_backBtn = makeNavBtn("←", "Zurück");
    m_fwdBtn = makeNavBtn("→", "Vorwärts");
    m_reloadBtn = makeNavBtn("↻", "Neu laden");
    connect(m_backBtn, &QPushButton::clicked, this, [this]() {
        if (m_historyIdx > 0) {
            --m_historyIdx;
            loadUrl(QUrl(m_history.at(m_historyIdx)), false);
        }
    });
    connect(m_fwdBtn, &QPushButton::clicked, this, [this]() {
        if (m_historyIdx + 1 < m_history.size()) {
            ++m_historyIdx;
            loadUrl(QUrl(m_history.at(m_historyIdx)), false);
        }
    });
    connect(m_reloadBtn, &QPushButton::clicked, this, [this]() {
        if (!m_currentUrl.isEmpty()) loadUrl(QUrl(m_currentUrl), false);
    });

    m_urlEdit = new QLineEdit;
    m_urlEdit->setPlaceholderText("URL eingeben (z. B. localhost:3000 oder https://...)");
    m_urlEdit->setStyleSheet(
        "QLineEdit { background: rgba(0,0,0,0.40); color: #f4f4f5; border: 1px solid rgba(255,255,255,0.10); "
        "border-radius: 12px; padding: 5px 12px; font-size: 12.5px; }"
        "QLineEdit:focus { border-color: #3b82f6; }"
    );
    connect(m_urlEdit, &QLineEdit::returnPressed, this, [this]() {
        navigateTo(m_urlEdit->text());
    });

    m_statusPill = new QLabel("Bereit");
    m_statusPill->setStyleSheet(
        "background: rgba(255,255,255,0.05); color: #a1a1aa; border: 1px solid rgba(255,255,255,0.08); "
        "border-radius: 10px; padding: 3px 9px; font-size: 11px;"
    );

    GlassButton::Style askSt{0.20, 0.35, 0.35, 11, "5px 12px", "#ffffff", "#ffffff", 12, 600, true};
    auto *askBtn = new GlassButton("An Agent", askSt);
    askBtn->setToolTip("Aktuelle URL als /browser Kontext an den aktiven Chat senden");
    connect(askBtn, &QPushButton::clicked, this, [this]() {
        if (!m_currentUrl.isEmpty()) {
            emit sendUrlToAgentRequested(m_currentUrl, m_currentTitle);
        }
    });

    GlassButton::Style extSt{0.06, 0.14, 0.10, 11, "5px 11px", "#d4d4d8", "#ffffff", 12, 500, false};
    auto *extBtn = new GlassButton("System-Browser", extSt);
    extBtn->setToolTip("Im Standard-Browser öffnen");
    connect(extBtn, &QPushButton::clicked, this, [this]() {
        if (!m_currentUrl.isEmpty()) {
            QDesktopServices::openUrl(QUrl(m_currentUrl));
        }
    });

    auto *closeBtn = makeNavBtn("×", "Browser schließen");
    connect(closeBtn, &QPushButton::clicked, this, &BrowserPaneWidget::closeRequested);

    hl->addWidget(m_backBtn);
    hl->addWidget(m_fwdBtn);
    hl->addWidget(m_reloadBtn);
    hl->addWidget(m_urlEdit, 1);
    hl->addWidget(m_statusPill);
    hl->addWidget(askBtn);
    hl->addWidget(extBtn);
    hl->addWidget(closeBtn);
    vl->addWidget(hdr);

    auto *bar = new QFrame;
    bar->setFixedHeight(34);
    bar->setStyleSheet("QFrame { background: rgba(16,16,20,0.92); border-bottom: 1px solid rgba(255,255,255,0.05); }");
    auto *bl = new QHBoxLayout(bar);
    bl->setContentsMargins(12, 4, 12, 4);
    bl->setSpacing(6);
    const QStringList quickUrls = {
        "http://localhost:3000",
        "http://localhost:5173",
        "http://localhost:8080",
        "https://github.com",
        "https://antigravity.google"
    };
    for (const QString &u : quickUrls) {
        auto *qb = new QPushButton(QUrl(u).host() + (QUrl(u).port() > 0 ? ":" + QString::number(QUrl(u).port()) : ""));
        qb->setCursor(Qt::PointingHandCursor);
        qb->setStyleSheet(
            "QPushButton { background: rgba(255,255,255,0.04); color: #a1a1aa; border: 1px solid rgba(255,255,255,0.06); "
            "border-radius: 9px; padding: 2px 9px; font-size: 11px; }"
            "QPushButton:hover { background: rgba(59,130,246,0.18); color: #ffffff; border-color: rgba(59,130,246,0.35); }"
        );
        connect(qb, &QPushButton::clicked, this, [this, u]() { navigateTo(u); });
        bl->addWidget(qb);
    }
    bl->addStretch();
    vl->addWidget(bar);

    m_view = new QTextBrowser;
    m_view->setOpenLinks(false);
    m_view->setStyleSheet(
        "QTextBrowser { background: #101014; color: #e4e4e7; border: none; padding: 18px; font-size: 13.5px; }"
    );
    connect(m_view, &QTextBrowser::anchorClicked, this, [this](const QUrl &link) {
        const QUrl resolved = QUrl(m_currentUrl).resolved(link);
        if (resolved.isValid()) loadUrl(resolved, true);
    });

    m_view->setHtml(
        "<div style='font-family: Inter, sans-serif; color: #e4e4e7; padding: 24px;'>"
        "<h2 style='color: #ffffff; margin-bottom: 8px;'>Antigravity Built-in Browser</h2>"
        "<p style='color: #a1a1aa;'>Gib oben eine URL ein (z. B. <code>localhost:3000</code>) oder wähle ein Quick-Bookmark, "
        "um Live-Seiten direkt neben deinem Agenten zu prüfen oder per <b>An Agent</b> an den Chat zu übergeben.</p>"
        "</div>"
    );
    vl->addWidget(m_view, 1);

    updateNavButtons();
}

BrowserPaneWidget::~BrowserPaneWidget() {
    if (m_activeReply) {
        m_activeReply->disconnect(this);
        m_activeReply->abort();
        m_activeReply->deleteLater();
    }
}

void BrowserPaneWidget::navigateTo(const QString &inputUrl) {
    QString raw = inputUrl.trimmed();
    if (raw.isEmpty()) return;
    if (!raw.contains("://")) {
        if (raw.startsWith("localhost") || raw.startsWith("127.0.0.1") || raw.startsWith("0.0.0.0")) {
            raw = "http://" + raw;
        } else {
            raw = "https://" + raw;
        }
    }
    const QUrl url(raw);
    if (!url.isValid()) return;
    loadUrl(url, true);
}

void BrowserPaneWidget::loadUrl(const QUrl &url, bool pushHistory) {
    if (m_activeReply) {
        m_activeReply->disconnect(this);
        m_activeReply->abort();
        m_activeReply->deleteLater();
        m_activeReply = nullptr;
    }

    m_currentUrl = url.toString();
    m_urlEdit->setText(m_currentUrl);

    if (pushHistory) {
        while (m_history.size() > m_historyIdx + 1) {
            m_history.removeLast();
        }
        if (m_history.isEmpty() || m_history.last() != m_currentUrl) {
            m_history.append(m_currentUrl);
            m_historyIdx = m_history.size() - 1;
        }
    }
    updateNavButtons();

    m_statusPill->setText("Lädt...");
    m_statusPill->setStyleSheet(
        "background: rgba(59,130,246,0.18); color: #93c5fd; border: 1px solid rgba(59,130,246,0.35); "
        "border-radius: 10px; padding: 3px 9px; font-size: 11px;"
    );

    QNetworkRequest req(url);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setHeader(QNetworkRequest::UserAgentHeader, "CodeForge-Antigravity-Browser/1.0");
    m_reqTimer.restart();
    QNetworkReply *reply = m_nam->get(req);
    m_activeReply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        if (m_activeReply != reply) {
            reply->deleteLater();
            return;
        }
        m_activeReply = nullptr;

        const qint64 ms = m_reqTimer.elapsed();
        const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();
        const auto err = reply->error();
        const QString errStr = reply->errorString();
        const QString contentType = reply->header(QNetworkRequest::ContentTypeHeader).toString();
        reply->deleteLater();

        if (err != QNetworkReply::NoError && body.isEmpty()) {
            m_statusPill->setText(code > 0 ? QString::number(code) : "Fehler");
            m_statusPill->setStyleSheet(
                "background: rgba(239,68,68,0.18); color: #fca5a5; border: 1px solid rgba(239,68,68,0.35); "
                "border-radius: 10px; padding: 3px 9px; font-size: 11px;"
            );
            m_view->setHtml(QString(
                "<div style='font-family: Inter, sans-serif; padding: 24px; color: #fca5a5;'>"
                "<h3>Seite konnte nicht geladen werden</h3>"
                "<p style='color: #a1a1aa;'>%1</p>"
                "<p style='color: #71717a;'>Tipp: Nutze <b>System-Browser</b> oben rechts für komplexe JS-Apps.</p>"
                "</div>"
            ).arg(errStr.toHtmlEscaped()));
            return;
        }

        m_statusPill->setText(QString("%1 · %2 ms").arg(code > 0 ? code : 200).arg(ms));
        m_statusPill->setStyleSheet(
            "background: rgba(34,197,94,0.15); color: #86efac; border: 1px solid rgba(34,197,94,0.35); "
            "border-radius: 10px; padding: 3px 9px; font-size: 11px;"
        );

        const QString text = QString::fromUtf8(body);
        QRegularExpression titleRe("<title[^>]*>(.*?)</title>", QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
        const auto tm = titleRe.match(text);
        m_currentTitle = tm.hasMatch() ? tm.captured(1).simplified() : m_currentUrl;

        if (contentType.contains("html", Qt::CaseInsensitive) || text.contains("<html", Qt::CaseInsensitive)) {
            m_view->setHtml(text);
        } else {
            m_view->setPlainText(text);
        }
    });
}

void BrowserPaneWidget::updateNavButtons() {
    m_backBtn->setEnabled(m_historyIdx > 0);
    m_fwdBtn->setEnabled(m_historyIdx + 1 < m_history.size());
    m_reloadBtn->setEnabled(!m_currentUrl.isEmpty());
}
