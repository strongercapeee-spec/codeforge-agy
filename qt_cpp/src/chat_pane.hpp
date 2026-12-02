#pragma once

#include "backend.hpp"
#include "composer.hpp"
#include "models.hpp"
#include <QElapsedTimer>
#include <QLabel>
#include <QPointer>
#include <QProcess>
#include <QScrollArea>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

class ChatPaneWidget : public QWidget {
    Q_OBJECT
public:
    ChatPaneWidget(CodeForgeBackend *backend,
                   const QString &paneId,
                   const QString &accountId,
                   const QString &accountName,
                   const QString &cwd,
                   const QString &model,
                   const QString &effort,
                   const QString &mode,
                   const QString &username,
                   QWidget *parent = nullptr);
    ~ChatPaneWidget() override;

    QString paneId;
    QString accountId;
    QString accountName;
    QString cwd;
    QString model;
    QString effort;
    QString mode;
    QString conversationId;
    QString agyConversationId;
    QString title = "New Conversation";
    QVector<ChatTurn> turns;

    bool isRunning() const { return m_proc != nullptr; }
    void abortTurn();
    void syncControls(const QVector<AccountInfo> &accounts,
                      const QVector<AgyModelInfo> &models,
                      const QString &username,
                      bool sendWithCtrl);
    void renderTurns();
    void startPrompt(const QString &prompt, const AppSettings &settings);

signals:
    void conversationUpdated();
    void accountChanged(const QString &paneId, const QString &accountId);
    void openTerminalRequested(const QString &paneId);
    void openFileRequested();
    void openUsageRequested();
    void slashActionRequested(const QString &paneId, const QString &cmd);
    void closeRequested(const QString &paneId);
    void deleteRequested(const QString &paneId);
    void splitRequested(const QString &paneId);
    void statusToastRequested(const QString &msg, bool error);

private:
    void wireComposer(ComposerCard *c);
    void onStdoutReady();
    void onProcFinished(int exitCode, QProcess::ExitStatus status);
    void processJsonLine(const QString &line);
    void tickStatus();

    CodeForgeBackend *m_backend;
    QString m_username;
    QStackedWidget *m_stack;
    QLabel *m_greetingLbl;
    QLabel *m_chatTitleLbl;
    ComposerCard *m_welcomeComposer;
    ComposerCard *m_chatComposer;
    QScrollArea *m_scroll;
    QWidget *m_transcriptCol;
    QVBoxLayout *m_transcriptLayout;
    QPointer<QLabel> m_liveStatusLbl;

    QProcess *m_proc = nullptr;
    QByteArray m_stdoutBuf;
    bool m_aborted = false;
    bool m_stickToBottom = true;
    bool m_rendering = false;
    int m_savedScrollVal = 0;
    QElapsedTimer m_elapsed;
    QTimer *m_timer;
    QTimer *m_renderThrottle = nullptr;
    AppSettings m_lastSettings;
};
