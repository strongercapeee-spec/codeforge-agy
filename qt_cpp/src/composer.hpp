#pragma once

#include "models.hpp"
#include "motion.hpp"
#include <QFrame>
#include <QHBoxLayout>
#include <QMimeData>
#include <QProcess>
#include <QStringList>
#include <QTextEdit>

class ComposerTextEdit : public QTextEdit {
    Q_OBJECT
public:
    explicit ComposerTextEdit(QWidget *parent = nullptr);
    bool sendWithCtrl = false;

signals:
    void submitRequested();
    void cycleModeRequested();
    void imagePasted(const QString &filePath);

protected:
    void keyPressEvent(QKeyEvent *e) override;
    bool canInsertFromMimeData(const QMimeData *source) const override;
    void insertFromMimeData(const QMimeData *source) override;

private:
    void adjustHeight();
};

class ComposerCard : public QFrame {
    Q_OBJECT
public:
    explicit ComposerCard(QWidget *parent = nullptr);

    void setAccounts(const QVector<AccountInfo> &accounts, const QString &currentId);
    void setCwd(const QString &cwd);
    void setModels(const QVector<AgyModelInfo> &models, const QString &currentModel);
    void setEffort(const QString &effort);
    void setMode(const QString &mode);
    void setSendWithCtrl(bool enabled);
    void setRunning(bool running);
    void focusInput();

signals:
    void sendRequested(const QString &prompt);
    void abortRequested();
    void accountChanged(const QString &accountId);
    void cwdChanged(const QString &cwd);
    void modelChanged(const QString &modelId);
    void effortChanged(const QString &effort);
    void modeChanged(const QString &mode);
    void openTerminalRequested();
    void openFileRequested();
    void openUsageRequested();
    void slashActionRequested(const QString &cmd);
    void statusToastRequested(const QString &msg, bool error);

private:
    void updateSendState();
    void onSubmit();
    void cycleMode();
    void pickCwd();
    void showAccountMenu();
    void showModelMenu();
    void showEffortMenu();
    void showModeMenu();
    void showPlusMenu();
    void showSlashMenu();
    void toggleMic();
    void addAttachedImage(const QString &filePath);
    void rebuildAttachments();

    bool m_running = false;
    bool m_recording = false;
    QProcess *m_micProc = nullptr;
    QVector<AccountInfo> m_accounts;
    QVector<AgyModelInfo> m_models;
    QString m_accountId = "-";
    QString m_cwd;
    QString m_modelId = "gemini-4-hydrogen-medium";
    QString m_effort = "medium";
    QString m_mode = "accept-edits";
    QStringList m_attachedImages;

    QWidget *m_attachStrip = nullptr;
    QHBoxLayout *m_attachLayout = nullptr;
    ComposerTextEdit *m_editor;
    GlassButton *m_accountBtn;
    GlassButton *m_cwdBtn;
    GlassButton *m_effortBtn;
    GlassButton *m_modelBtn;
    GlassButton *m_modeBtn;
    GlassButton *m_micBtn;
    QPushButton *m_sendBtn;
};
