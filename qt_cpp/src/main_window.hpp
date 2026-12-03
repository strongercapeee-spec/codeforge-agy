#pragma once

#include "backend.hpp"
#include "chat_pane.hpp"
#include "models.hpp"
#include "sidebar.hpp"
#include <QMainWindow>
#include <QSplitter>
#include <QStackedWidget>

class AntigravityMainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit AntigravityMainWindow(CodeForgeBackend *backend, QWidget *parent = nullptr);

    void reloadState();
    void newChatPane(const QString &accountId = {}, bool replaceEmpty = true);
    void newTerminalPane(const QString &accountId = {}, const QString &cwd = {});
    void openBrowserPane(const QString &url = {});
    void openCodeFile();
    void runSelfCheck(bool silentIfOk = true);
    void openConversation(const QString &accountId, const QString &convId);
    void deleteConversation(const QString &accountId, const QString &convId);
    void togglePin(const QString &convId);
    void openSettings(const QString &section = "general");
    void runSetupWizard();

private:
    void toggleSidebar();
    void refreshWeeklyAll();
    void addAccount();
    void renameAccount(const QString &accountId);
    void logoutAccount(const QString &accountId);
    void deleteAccount(const QString &accountId);
    void closeChatPane(const QString &paneId);
    void deleteChatPane(const QString &paneId);
    void splitChatPane(const QString &paneId);
    void closeAuxiliaryPane(QWidget *w);
    void abortActive();
    AccountInfo primaryAccount() const;
    ChatPaneWidget *findChatPane(const QString &paneId) const;

    CodeForgeBackend *m_backend;
    AppSettings m_settings;
    QVector<AccountInfo> m_accounts;
    AntigravitySidebar *m_sidebar;
    QStackedWidget *m_centerStack = nullptr;
    QSplitter *m_splitter;
    class AntigravitySettingsDialog *m_settingsView = nullptr;
    QVector<QWidget *> m_panes;
    int m_activeIdx = 0;
    class GlassButton *m_poolPillBtn = nullptr;
    class GlassToast *m_toast = nullptr;
};
