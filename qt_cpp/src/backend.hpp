#pragma once

#include "models.hpp"
#include <QProcessEnvironment>

class CodeForgeBackend {
public:
    CodeForgeBackend();

    QString realHome() const { return m_realHome; }
    QString codeforgeHome() const { return m_codeforgeHome; }
    QString accountsRoot() const { return m_accountsRoot; }
    QString weeklyCacheDir() const { return m_weeklyCacheDir; }
    QString homeFor(const QString &accountId) const;
    QString chatHistoryDir(const QString &accountId) const;

    AppSettings loadSettings() const;
    void saveSettings(const AppSettings &s) const;

    AgyDiscovery discoverAgy(const QString &customPath = {}) const;
    AgyDiscovery discoverClaude(const QString &customPath = {}) const;
    QProcessEnvironment isolatedEnv(const QString &accountId) const;
    QProcessEnvironment claudeEnv(const QString &accountId, const AppSettings &s) const;
    QVector<AgyModelInfo> fallbackModels() const;

    QVector<AccountInfo> listAccounts() const;
    AccountInfo createAccount(const QString &name) const;
    void renameAccount(const QString &accountId, const QString &newName) const;
    void logoutAccount(const QString &accountId) const;
    void deleteAccount(const QString &accountId) const;
    bool isAccountLoggedIn(const QString &accountId) const { return hasToken(accountId); }
    QString accountEmailFor(const QString &accountId) const { return accountEmail(accountId); }

    WeeklyLimitStatus loadWeeklyStatus(const QString &accountId) const;
    WeeklyLimitStatus refreshWeeklyFor(const QString &accountId, const AppSettings &s) const;

    QVector<ConversationSummary> listConversations() const;
    ConversationDetail loadConversation(const QString &accountId, const QString &convId) const;
    void saveConversation(const ConversationDetail &detail) const;
    void deleteConversation(const QString &accountId, const QString &convId) const;

private:
    QString accountName(const QString &accountId) const;
    QString accountEmail(const QString &accountId) const;
    bool hasToken(const QString &accountId) const;
    QVector<WeeklyLimitItem> parseWeeklyLines(const QString &raw) const;

    QString m_realHome;
    QString m_codeforgeHome;
    QString m_accountsRoot;
    QString m_weeklyCacheDir;
    QString m_settingsFile;
};
