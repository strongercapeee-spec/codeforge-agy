#pragma once

#include "backend.hpp"
#include "models.hpp"
#include "motion.hpp"
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QWidget>

class AntigravitySettingsDialog : public QWidget {
    Q_OBJECT
public:
    AntigravitySettingsDialog(const AppSettings &settings,
                              const AgyDiscovery &agy,
                              const QVector<AccountInfo> &accounts,
                              const QVector<AgyModelInfo> &models,
                              CodeForgeBackend *backend,
                              QWidget *parent = nullptr);

    void selectSection(const QString &key);
    void setAccounts(const QVector<AccountInfo> &accounts);

signals:
    void settingsSaved(const AppSettings &next);
    void closeRequested();
    void refreshWeeklyRequested();
    void addAccountRequested();
    void loginAccountRequested(const QString &accountId);
    void accountsChanged();

private:
    QWidget *buildGeneralPage();
    QWidget *buildAppearancePage();
    QWidget *buildNotificationsPage();
    QWidget *buildModelsPage();
    QWidget *buildAccountsPage();
    QWidget *buildShortcutsPage();
    QWidget *buildApplicationPage();
    void rebuildAccountsList();
    void rebuildUsageSummary();
    void checkAllAccountsUsage();

    AppSettings m_form;
    AgyDiscovery m_agy;
    QVector<AccountInfo> m_accounts;
    QVector<AgyModelInfo> m_models;
    CodeForgeBackend *m_backend;
    QStackedWidget *m_stack;
    QHash<QString, QPushButton *> m_navBtns;
    QHash<QString, QPushButton *> m_layoutCards;
    QVBoxLayout *m_accountsListLayout = nullptr;
    QVBoxLayout *m_usageSummaryLayout = nullptr;
    QPushButton *m_usageCheckBtn = nullptr;
    bool m_usageChecking = false;
    GlassToast *m_toast = nullptr;
};
