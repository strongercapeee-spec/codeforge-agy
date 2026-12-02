#pragma once

#include "models.hpp"
#include "motion.hpp"
#include <QFrame>
#include <QHash>
#include <QLabel>
#include <QProgressBar>
#include <QVBoxLayout>

class AntigravitySidebar : public QFrame {
    Q_OBJECT
public:
    explicit AntigravitySidebar(QWidget *parent = nullptr);

    void refresh(const QVector<AccountInfo> &accounts,
                 const QVector<ConversationSummary> &conversations,
                 const QStringList &pinnedIds,
                 const QString &activeConvId = {},
                 int tokensPer100M = 5);

signals:
    void newConversationRequested();
    void automationsRequested();
    void customizationsRequested();
    void settingsRequested();
    void addAccountRequested();
    void filterRequested();
    void startChatForAccount(const QString &accountId);
    void startTerminalForAccount(const QString &accountId);
    void renameAccountRequested(const QString &accountId);
    void logoutAccountRequested(const QString &accountId);
    void deleteAccountRequested(const QString &accountId);
    void openConversationRequested(const QString &accountId, const QString &convId);
    void deleteConversationRequested(const QString &accountId, const QString &convId);
    void togglePinRequested(const QString &convId);

private:
    QWidget *makeConvRow(const ConversationSummary &conv, const QString &activeConvId, bool pinned, int indent);

    QVBoxLayout *m_bodyLayout;
    QPushButton *m_poolBtn = nullptr;
    QLabel *m_poolSubLbl = nullptr;
    QProgressBar *m_poolBar = nullptr;
    QHash<QString, bool> m_expanded;
    QHash<QString, bool> m_showAll;
};
