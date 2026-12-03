#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

struct WeeklyLimitItem {
    QString group;
    QString remaining;
    int percent = 0;
    QString resetsAt;
};

struct WeeklyLimitStatus {
    QVector<WeeklyLimitItem> items;
    QString resetLabel;
    int fiveHourPercent = -1;
    QString fiveHourReset;
    bool needsRefresh = true;
};

struct AccountInfo {
    QString id;
    QString name;
    QString email;
    QString plan = "Free";
    bool isMain = false;
    bool loggedIn = false;
    QString homePath;
    WeeklyLimitStatus weekly;
};

inline int effectiveAccountQuota(const AccountInfo &acc) {
    if (!acc.loggedIn) return 0;
    int weekly = -1;
    for (const auto &it : acc.weekly.items) {
        if (it.group == "Gemini") { weekly = it.percent; break; }
    }
    const int h5 = acc.weekly.fiveHourPercent;
    if (weekly >= 0 && h5 >= 0) return qMin(weekly, h5);
    if (weekly >= 0) return weekly;
    if (h5 >= 0) return h5;
    return -1;
}

inline QString formatApproxTokens(int pctSum, int tokensPer100PctM = 5) {
    const double totalTokens = (static_cast<double>(qMax(0, pctSum)) / 100.0) * (tokensPer100PctM * 1000000.0);
    if (totalTokens >= 1000000.0) {
        return QString("ca. %1M Token").arg(totalTokens / 1000000.0, 0, 'f', 1);
    }
    if (totalTokens >= 1000.0) {
        return QString("ca. %1k Token").arg(qRound(totalTokens / 1000.0));
    }
    return QString("ca. %1 Token").arg(qRound(totalTokens));
}

inline QString formatApproxAgentLines(int pctSum, int tokensPer100PctM = 5) {
    // Realistic coding-agent overhead (~1,500 tokens per final code line due to repeated context, tool calls & thinking)
    const double totalTokens = (static_cast<double>(qMax(0, pctSum)) / 100.0) * (tokensPer100PctM * 1000000.0);
    const double lines = totalTokens / 1500.0;
    if (lines >= 1000.0) {
        return QString("~%1k Agent-Zeilen").arg(lines / 1000.0, 0, 'f', 1);
    }
    return QString("~%1 Agent-Zeilen").arg(qRound(lines));
}

struct AgyDiscovery {
    bool found = false;
    QString path;
    QString source = "missing";
    QString platform = "linux";
};

struct AgyModelInfo {
    QString id;
    QString label;
    QString group;
    QString badge;
};

struct AppSettings {
    QString agyPath;
    QString defaultCwd;
    bool dangerousSkipPermissions = false;
    QString username = "Paul";
    QString defaultModel = "gemini-4-hydrogen-medium";
    QString defaultEffort = "medium";
    QString defaultMode = "accept-edits";
    QString interfaceLayout = "engineering";
    QString queuedMessages = "queue";
    QString sendKey = "enter";
    int voiceVolume = 100;
    bool aiCreditOverages = false;
    bool autoFailover = true;
    bool showTokenMetrics = true;
    bool notifyOnFinish = true;
    bool selfTestEnabled = true;
    bool browserEnabled = true;
    int estTokensPerAccountM = 5;
    QString claudePath;
    QString anthropicApiKey;
    QString anthropicBaseUrl;
    QString extraArgs;
    bool setupCompleted = false;
    QStringList pinnedConversations;
};

inline bool isClaudeCodeModel(const QString &modelId) {
    return modelId.startsWith("claude-code:");
}

struct ChatToolStep {
    QString id;
    QString name;
    QString title;
    QString summary;
    QString status = "running";
    QString output;
};

struct ChatTurn {
    QString id;
    QString prompt;
    QString reasoning;
    QString response;
    QVector<ChatToolStep> tools;
    QString status = "running";
    QString error;
    QString model;
    QString effort;
    QString mode;
    double durationSecs = 0.0;
    int inputTokens = 0;
    int outputTokens = 0;
    int thinkingTokens = 0;
    int cacheTokens = 0;
    double costUsd = 0.0;
    qint64 createdAt = 0;
};

struct ConversationSummary {
    QString conversationId;
    QString accountId;
    QString accountName;
    QString title;
    QString preview;
    QString cwd;
    int stepCount = 0;
    qint64 updatedAt = 0;
    QString model;
};

struct ConversationDetail {
    QString conversationId;
    QString accountId;
    QString accountName;
    QString title;
    QString cwd;
    QString model;
    QString effort;
    QString mode;
    qint64 updatedAt = 0;
    QVector<ChatTurn> turns;
};
