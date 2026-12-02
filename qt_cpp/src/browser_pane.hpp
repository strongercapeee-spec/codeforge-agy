#pragma once

#include <QElapsedTimer>
#include <QLabel>
#include <QLineEdit>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QPushButton>
#include <QStringList>
#include <QTextBrowser>
#include <QUrl>
#include <QWidget>

class BrowserPaneWidget : public QWidget {
    Q_OBJECT
public:
    explicit BrowserPaneWidget(QWidget *parent = nullptr);
    ~BrowserPaneWidget() override;

    void navigateTo(const QString &inputUrl);
    QString currentUrl() const { return m_currentUrl; }

signals:
    void closeRequested();
    void sendUrlToAgentRequested(const QString &url, const QString &pageTitle);

private:
    void loadUrl(const QUrl &url, bool pushHistory = true);
    void updateNavButtons();

    QNetworkAccessManager *m_nam = nullptr;
    QPointer<QNetworkReply> m_activeReply;
    QElapsedTimer m_reqTimer;

    QPushButton *m_backBtn = nullptr;
    QPushButton *m_fwdBtn = nullptr;
    QPushButton *m_reloadBtn = nullptr;
    QLineEdit *m_urlEdit = nullptr;
    QLabel *m_statusPill = nullptr;
    QTextBrowser *m_view = nullptr;

    QStringList m_history;
    int m_historyIdx = -1;
    QString m_currentUrl;
    QString m_currentTitle;
};
