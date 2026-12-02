#pragma once

#include "backend.hpp"
#include "motion.hpp"
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QFileSystemWatcher>
#include <QLabel>
#include <QLineEdit>
#include <QProcess>
#include <QRegularExpression>
#include <QSocketNotifier>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QClipboard>
#include <QApplication>
#include <pty.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>

class AccountLoginDialog : public QDialog {
public:
    AccountLoginDialog(CodeForgeBackend *backend, const QString &accountId, const QString &agyPath, QWidget *parent = nullptr)
        : QDialog(parent), m_backend(backend), m_accountId(accountId), m_agyPath(agyPath) {
        setWindowTitle("Google Sign-In");
        setFixedSize(460, 250);
        setStyleSheet("QDialog { background-color: #141418; border: 1px solid rgba(255,255,255,0.10); border-radius: 14px; }");

        auto *vl = new QVBoxLayout(this);
        vl->setContentsMargins(24, 22, 24, 20);
        vl->setSpacing(12);

        auto *title = new QLabel("Sign in with Google");
        title->setStyleSheet("color: #ffffff; font-size: 16px; font-weight: 600; background: transparent;");
        vl->addWidget(title);

        m_statusLbl = new QLabel("Starting Antigravity CLI and waiting for Google login link...");
        m_statusLbl->setWordWrap(true);
        m_statusLbl->setStyleSheet("color: #a1a1aa; font-size: 12.5px; background: transparent;");
        vl->addWidget(m_statusLbl);

        auto *btnRow = new QHBoxLayout;
        btnRow->setSpacing(8);
        m_openBtn = new QPushButton("Open Login Link");
        m_openBtn->setEnabled(false);
        m_openBtn->setCursor(Qt::PointingHandCursor);
        m_openBtn->setStyleSheet(
            "QPushButton { background: #3b82f6; color: #ffffff; border: none; border-radius: 10px; padding: 7px 14px; font-size: 12px; font-weight: 600; }"
            "QPushButton:hover { background: #2563eb; }"
            "QPushButton:disabled { background: rgba(255,255,255,0.08); color: #71717a; }"
        );
        connect(m_openBtn, &QPushButton::clicked, this, [this]() {
            if (!m_loginUrl.isEmpty()) QDesktopServices::openUrl(QUrl(m_loginUrl));
        });
        btnRow->addWidget(m_openBtn);

        m_copyBtn = new QPushButton("Copy Link");
        m_copyBtn->setEnabled(false);
        m_copyBtn->setCursor(Qt::PointingHandCursor);
        m_copyBtn->setStyleSheet(
            "QPushButton { background: #232329; color: #e4e4e7; border: 1px solid rgba(255,255,255,0.09); border-radius: 10px; padding: 7px 14px; font-size: 12px; }"
            "QPushButton:hover { background: #2c2c34; }"
            "QPushButton:disabled { color: #52525b; }"
        );
        connect(m_copyBtn, &QPushButton::clicked, this, [this]() {
            if (!m_loginUrl.isEmpty()) QApplication::clipboard()->setText(m_loginUrl);
        });
        btnRow->addWidget(m_copyBtn);
        btnRow->addStretch();
        vl->addLayout(btnRow);

        auto *codeLbl = new QLabel("Authorization Code aus dem Browser hier eingeben:");
        codeLbl->setStyleSheet("color: #e4e4e7; font-size: 12px; font-weight: 500; background: transparent;");
        vl->addWidget(codeLbl);

        auto *codeRow = new QHBoxLayout;
        codeRow->setSpacing(8);
        m_codeEdit = new QLineEdit;
        m_codeEdit->setPlaceholderText("Code aus dem Browser hier einfuegen...");
        m_codeEdit->setStyleSheet(
            "QLineEdit { background: #1c1c22; color: #f4f4f5; border: 1px solid rgba(59,130,246,0.45); border-radius: 10px; padding: 8px 12px; font-size: 12.5px; }"
            "QLineEdit:focus { border-color: #3b82f6; background: rgba(59,130,246,0.08); }"
        );
        connect(m_codeEdit, &QLineEdit::returnPressed, this, &AccountLoginDialog::sendCode);
        codeRow->addWidget(m_codeEdit, 1);

        auto *sendCodeBtn = new QPushButton("Anmelden");
        sendCodeBtn->setCursor(Qt::PointingHandCursor);
        sendCodeBtn->setStyleSheet(
            "QPushButton { background: #3b82f6; color: #ffffff; border: none; border-radius: 10px; padding: 8px 16px; font-size: 12px; font-weight: 600; }"
            "QPushButton:hover { background: #2563eb; }"
        );
        connect(sendCodeBtn, &QPushButton::clicked, this, &AccountLoginDialog::sendCode);
        codeRow->addWidget(sendCodeBtn);
        vl->addLayout(codeRow);

        vl->addStretch();

        auto *foot = new QHBoxLayout;
        foot->addStretch();
        auto *cancelBtn = new QPushButton("Cancel");
        cancelBtn->setCursor(Qt::PointingHandCursor);
        cancelBtn->setStyleSheet(
            "QPushButton { background: transparent; color: #a1a1aa; border: 1px solid rgba(255,255,255,0.10); border-radius: 10px; padding: 6px 16px; font-size: 12px; }"
            "QPushButton:hover { background: rgba(255,255,255,0.06); color: #ffffff; }"
        );
        connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
        foot->addWidget(cancelBtn);
        vl->addLayout(foot);

        m_pollTimer = new QTimer(this);
        m_pollTimer->setInterval(700);
        connect(m_pollTimer, &QTimer::timeout, this, &AccountLoginDialog::checkLoggedIn);
        m_pollTimer->start();

        startPty();
    }

    ~AccountLoginDialog() override {
        cleanupPty();
    }

private:
    void startPty() {
        const auto env = m_backend->isolatedEnv(m_accountId);
        const QString home = m_backend->homeFor(m_accountId);
        QDir().mkpath(home + "/.config");
        QDir().mkpath(home + "/.local/share");
        QDir().mkpath(home + "/.local/state");
        QDir().mkpath(home + "/.cache");

        int masterFd = -1, slaveFd = -1;
        if (openpty(&masterFd, &slaveFd, nullptr, nullptr, nullptr) != 0) {
            m_statusLbl->setText("Failed to open PTY for login.");
            return;
        }
        pid_t pid = fork();
        if (pid == 0) {
            setsid();
            dup2(slaveFd, STDIN_FILENO);
            dup2(slaveFd, STDOUT_FILENO);
            dup2(slaveFd, STDERR_FILENO);
            ::close(masterFd);
            ::close(slaveFd);
            setenv("TERM", "xterm-256color", 1);
            for (const auto &k : env.keys()) {
                setenv(k.toUtf8().constData(), env.value(k).toUtf8().constData(), 1);
            }
            const QByteArray bin = m_agyPath.toUtf8();
            execl(bin.constData(), bin.constData(), nullptr);
            _exit(127);
        } else if (pid > 0) {
            ::close(slaveFd);
            m_masterFd = masterFd;
            m_pid = pid;
            fcntl(masterFd, F_SETFL, O_NONBLOCK);
            m_notifier = new QSocketNotifier(masterFd, QSocketNotifier::Read, this);
            connect(m_notifier, &QSocketNotifier::activated, this, &AccountLoginDialog::readPty);
        }
    }

    void readPty() {
        if (m_masterFd < 0) return;
        char buf[4096];
        ssize_t n = ::read(m_masterFd, buf, sizeof(buf));
        if (n <= 0) return;
        QString chunk = QString::fromUtf8(buf, int(n));
        static const QRegularExpression ansiRe("\\x1b\\[[0-9;?]*[ -/]*[@-~]");
        chunk.remove(ansiRe);
        m_ptyText += chunk;

        // Auto-confirm initial trust / browser prompts if agy waits on Enter
        if (!m_sentInitialEnter && (m_ptyText.contains("Press Enter", Qt::CaseInsensitive) || m_ptyText.contains("Login", Qt::CaseInsensitive))) {
            m_sentInitialEnter = true;
            ::write(m_masterFd, "\r", 1);
        }

        static const QRegularExpression urlRe(R"(https://accounts\.google\.com/[^\s\x00-\x1f"'>]+|https://[^\s\x00-\x1f"'>]*oauth[^\s\x00-\x1f"'>]*)");
        const auto m = urlRe.match(m_ptyText);
        if (m.hasMatch()) {
            const QString url = m.captured(0);
            if (url != m_loginUrl) {
                m_loginUrl = url;
                m_openBtn->setEnabled(true);
                m_copyBtn->setEnabled(true);
                m_statusLbl->setText("Browser geoeffnet! Bitte Google-Login abschliessen und den Code aus dem Browser unten einfuegen.");
                QDesktopServices::openUrl(QUrl(m_loginUrl));
                m_codeEdit->setFocus();
            }
        }
    }

    void sendCode() {
        const QString code = m_codeEdit->text().trimmed();
        if (code.isEmpty() || m_masterFd < 0) return;
        const QByteArray data = (code + "\r").toUtf8();
        ::write(m_masterFd, data.constData(), size_t(data.size()));
        m_codeEdit->clear();
        m_statusLbl->setText("Verifying code with Antigravity CLI...");
    }

    void checkLoggedIn() {
        if (m_backend->isAccountLoggedIn(m_accountId)) {
            m_pollTimer->stop();
            accept();
        }
    }

    void cleanupPty() {
        if (m_notifier) { m_notifier->setEnabled(false); m_notifier->deleteLater(); m_notifier = nullptr; }
        if (m_masterFd >= 0) { ::close(m_masterFd); m_masterFd = -1; }
        if (m_pid > 0) { ::kill(m_pid, SIGTERM); m_pid = -1; }
    }

    CodeForgeBackend *m_backend;
    QString m_accountId;
    QString m_agyPath;
    QLabel *m_statusLbl;
    QPushButton *m_openBtn;
    QPushButton *m_copyBtn;
    QLineEdit *m_codeEdit;
    QTimer *m_pollTimer;
    QSocketNotifier *m_notifier = nullptr;
    int m_masterFd = -1;
    pid_t m_pid = -1;
    QString m_ptyText;
    QString m_loginUrl;
    bool m_sentInitialEnter = false;
};
