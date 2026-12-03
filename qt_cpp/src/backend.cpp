#include "backend.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUuid>

CodeForgeBackend::CodeForgeBackend() {
    m_realHome = qEnvironmentVariable("CODEFORGE_REAL_HOME");
    if (m_realHome.isEmpty()) m_realHome = QDir::homePath();

    m_codeforgeHome = qEnvironmentVariable("CODEFORGE_HOME");
    if (m_codeforgeHome.isEmpty()) m_codeforgeHome = m_realHome + "/.codeforge";

    m_accountsRoot = m_codeforgeHome + "/agy-accounts";
    m_weeklyCacheDir = m_codeforgeHome + "/weekly-limits";
    m_settingsFile = m_codeforgeHome + "/gui-settings.json";

    QDir().mkpath(m_codeforgeHome);
    QDir().mkpath(m_accountsRoot);
    QDir().mkpath(m_weeklyCacheDir);
}

QString CodeForgeBackend::homeFor(const QString &accountId) const {
    return (accountId == "-") ? m_realHome : (m_accountsRoot + "/" + accountId);
}

QString CodeForgeBackend::chatHistoryDir(const QString &accountId) const {
    const QString name = (accountId == "-") ? "_main" : accountId;
    return m_codeforgeHome + "/chat-history/" + name;
}

AppSettings CodeForgeBackend::loadSettings() const {
    AppSettings s;
    s.defaultCwd = m_realHome;
    QFile f(m_settingsFile);
    if (!f.open(QIODevice::ReadOnly)) return s;
    const auto doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return s;
    const auto o = doc.object();
    s.agyPath = o.value("agyPath").toString();
    const QString cwd = o.value("defaultCwd").toString();
    if (!cwd.isEmpty()) s.defaultCwd = cwd;
    s.dangerousSkipPermissions = o.value("dangerousSkipPermissions").toBool(false);
    const QString uname = o.value("username").toString();
    if (!uname.isEmpty()) s.username = uname;
    s.defaultModel = o.value("defaultModel").toString("gemini-4-hydrogen-medium");
    s.defaultEffort = o.value("defaultEffort").toString("medium");
    s.defaultMode = o.value("defaultMode").toString("accept-edits");
    s.interfaceLayout = o.value("interfaceLayout").toString("engineering");
    s.queuedMessages = o.value("queuedMessages").toString("queue");
    s.sendKey = o.value("sendKey").toString("enter");
    s.voiceVolume = o.value("voiceVolume").toInt(100);
    s.aiCreditOverages = o.value("aiCreditOverages").toBool(false);
    s.autoFailover = o.value("autoFailover").toBool(true);
    s.showTokenMetrics = o.value("showTokenMetrics").toBool(true);
    s.notifyOnFinish = o.value("notifyOnFinish").toBool(true);
    s.selfTestEnabled = o.value("selfTestEnabled").toBool(true);
    s.browserEnabled = o.value("browserEnabled").toBool(true);
    s.estTokensPerAccountM = qBound(1, o.value("estTokensPerAccountM").toInt(5), 100);
    s.claudePath = o.value("claudePath").toString();
    s.anthropicApiKey = o.value("anthropicApiKey").toString();
    s.anthropicBaseUrl = o.value("anthropicBaseUrl").toString();
    s.extraArgs = o.value("extraArgs").toString();
    s.setupCompleted = o.value("setupCompleted").toBool(false);
    for (const auto &v : o.value("pinnedConversations").toArray()) {
        s.pinnedConversations.append(v.toString());
    }
    return s;
}

void CodeForgeBackend::saveSettings(const AppSettings &s) const {
    QJsonObject o;
    o["agyPath"] = s.agyPath;
    o["defaultCwd"] = s.defaultCwd;
    o["dangerousSkipPermissions"] = s.dangerousSkipPermissions;
    o["username"] = s.username;
    o["defaultModel"] = s.defaultModel;
    o["defaultEffort"] = s.defaultEffort;
    o["defaultMode"] = s.defaultMode;
    o["interfaceLayout"] = s.interfaceLayout;
    o["queuedMessages"] = s.queuedMessages;
    o["sendKey"] = s.sendKey;
    o["voiceVolume"] = s.voiceVolume;
    o["aiCreditOverages"] = s.aiCreditOverages;
    o["autoFailover"] = s.autoFailover;
    o["showTokenMetrics"] = s.showTokenMetrics;
    o["notifyOnFinish"] = s.notifyOnFinish;
    o["selfTestEnabled"] = s.selfTestEnabled;
    o["browserEnabled"] = s.browserEnabled;
    o["estTokensPerAccountM"] = s.estTokensPerAccountM;
    o["claudePath"] = s.claudePath;
    o["anthropicApiKey"] = s.anthropicApiKey;
    o["anthropicBaseUrl"] = s.anthropicBaseUrl;
    o["extraArgs"] = s.extraArgs;
    o["setupCompleted"] = s.setupCompleted;
    QJsonArray pins;
    for (const auto &p : s.pinnedConversations) pins.append(p);
    o["pinnedConversations"] = pins;

    QFile f(m_settingsFile);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
    }
}

AgyDiscovery CodeForgeBackend::discoverAgy(const QString &customPath) const {
    AgyDiscovery d;
#ifdef Q_OS_WIN
    d.platform = "windows";
#elif defined(Q_OS_MACOS)
    d.platform = "macos";
#else
    d.platform = "linux";
#endif
    const QString c = customPath.trimmed();
    if (!c.isEmpty()) {
        if (QFileInfo::exists(c) && QFileInfo(c).isFile()) {
            d.found = true; d.path = c; d.source = "settings";
            return d;
        }
        const QString found = QStandardPaths::findExecutable(c);
        if (!found.isEmpty()) {
            d.found = true; d.path = found; d.source = "settings";
            return d;
        }
    }
    const QString envBin = qEnvironmentVariable("CODEFORGE_AGY_BIN").trimmed();
    if (!envBin.isEmpty() && QFileInfo::exists(envBin)) {
        d.found = true; d.path = envBin; d.source = "env";
        return d;
    }
    const QString inPath = QStandardPaths::findExecutable("agy");
    if (!inPath.isEmpty()) {
        d.found = true; d.path = inPath; d.source = "PATH";
        return d;
    }
    const QStringList candidates = {
        m_realHome + "/.local/bin/agy",
        m_realHome + "/.gemini/antigravity-cli/bin/agy",
        "/usr/local/bin/agy",
        "/usr/bin/agy",
    };
    for (const auto &cand : candidates) {
        if (QFileInfo::exists(cand) && QFileInfo(cand).isFile()) {
            d.found = true; d.path = cand; d.source = "probe";
            return d;
        }
    }
    return d;
}

AgyDiscovery CodeForgeBackend::discoverClaude(const QString &customPath) const {
    AgyDiscovery d;
#ifdef Q_OS_WIN
    d.platform = "windows";
#elif defined(Q_OS_MACOS)
    d.platform = "macos";
#else
    d.platform = "linux";
#endif
    const QString c = customPath.trimmed();
    if (!c.isEmpty()) {
        if (QFileInfo::exists(c) && QFileInfo(c).isFile()) {
            d.found = true; d.path = c; d.source = "settings";
            return d;
        }
        const QString found = QStandardPaths::findExecutable(c);
        if (!found.isEmpty()) {
            d.found = true; d.path = found; d.source = "settings";
            return d;
        }
    }
    const QString envBin = qEnvironmentVariable("CODEFORGE_CLAUDE_BIN").trimmed();
    if (!envBin.isEmpty() && QFileInfo::exists(envBin)) {
        d.found = true; d.path = envBin; d.source = "env";
        return d;
    }
    const QString inPath = QStandardPaths::findExecutable("claude");
    if (!inPath.isEmpty()) {
        d.found = true; d.path = inPath; d.source = "PATH";
        return d;
    }
    const QStringList candidates = {
        m_realHome + "/.local/bin/claude",
        "/usr/local/bin/claude",
        "/usr/bin/claude",
    };
    for (const auto &cand : candidates) {
        if (QFileInfo::exists(cand) && QFileInfo(cand).isFile()) {
            d.found = true; d.path = cand; d.source = "probe";
            return d;
        }
    }
    return d;
}

QProcessEnvironment CodeForgeBackend::claudeEnv(const QString &accountId, const AppSettings &s) const {
    Q_UNUSED(accountId);
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("NO_COLOR", "1");
    env.insert("FORCE_COLOR", "0");
    const QString key = s.anthropicApiKey.trimmed();
    QString baseUrl = s.anthropicBaseUrl.trimmed();
    if (!key.isEmpty()) {
        if (key.startsWith("sk-ant-fai-")) {
            env.remove("ANTHROPIC_API_KEY");
            env.insert("ANTHROPIC_AUTH_TOKEN", key);
            if (baseUrl.isEmpty()) baseUrl = "https://api.fableaiapi.com";
        } else {
            env.insert("ANTHROPIC_API_KEY", key);
        }
    }
    if (!baseUrl.isEmpty()) {
        env.insert("ANTHROPIC_BASE_URL", baseUrl);
    }
    return env;
}

QProcessEnvironment CodeForgeBackend::isolatedEnv(const QString &accountId) const {
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("NO_COLOR", "1");
    env.insert("FORCE_COLOR", "0");
    if (accountId == "-") return env;
    const QString home = homeFor(accountId);
    QDir().mkpath(home + "/.config");
    QDir().mkpath(home + "/.local/share");
    QDir().mkpath(home + "/.local/state");
    QDir().mkpath(home + "/.cache");
    env.insert("HOME", home);
    env.insert("USERPROFILE", home);
    env.insert("SSH_CONNECTION", "127.0.0.1 0 127.0.0.1 0");
    env.insert("SSH_CLIENT", "127.0.0.1 0 0");
    env.insert("SSH_TTY", "codeforge-agy");
    env.insert("XDG_CONFIG_HOME", home + "/.config");
    env.insert("XDG_DATA_HOME", home + "/.local/share");
    env.insert("XDG_STATE_HOME", home + "/.local/state");
    env.insert("XDG_CACHE_HOME", home + "/.cache");
    return env;
}

QVector<AgyModelInfo> CodeForgeBackend::fallbackModels() const {
    return {
        {"gemini-4-hydrogen-high", "Gemini 4 Hydrogen High", "Gemini", ""},
        {"gemini-4-hydrogen-xhigh", "Gemini 4 Hydrogen XHigh", "Gemini", ""},
        {"gemini-4-hydrogen-medium", "Gemini 4 Hydrogen Medium", "Gemini", "New"},
        {"gemini-4-hydrogen-low", "Gemini 4 Hydrogen Low", "Gemini", ""},
        {"gemini-4-neon-high", "Gemini 4 Neon High", "Gemini", ""},
        {"gemini-4-carbon-high", "Gemini 4 Carbon High", "Gemini", ""},
        {"claude-opus-5-5-high", "Claude Opus 5.5 High", "Claude", ""},
        {"claude-sonnet-5-5-high", "Claude Sonnet 5.5 High", "Claude", ""},
        {"claude-code:sonnet", "Claude Sonnet (Claude Code)", "Claude Code (API Key)", "API"},
        {"claude-code:opus", "Claude Opus (Claude Code)", "Claude Code (API Key)", "API"},
        {"claude-code:haiku", "Claude Haiku (Claude Code)", "Claude Code (API Key)", "API"},
    };
}

QString CodeForgeBackend::accountName(const QString &accountId) const {
    if (accountId == "-") {
        const QString em = accountEmail(accountId);
        return em.isEmpty() ? "Main Account" : em;
    }
    const QString em = accountEmail(accountId);
    if (!em.isEmpty()) return em;
    QFile f(homeFor(accountId) + "/.codeforge-name");
    if (f.open(QIODevice::ReadOnly)) {
        const QString t = QString::fromUtf8(f.readAll()).trimmed();
        if (!t.isEmpty()) return t;
    }
    return "Account (" + accountId.left(6) + ")";
}

QString CodeForgeBackend::accountEmail(const QString &accountId) const {
    const QDir logDir(homeFor(accountId) + "/.gemini/antigravity-cli/log");
    if (!logDir.exists()) return {};
    const auto files = logDir.entryInfoList({"*.log"}, QDir::Files, QDir::Time);
    static const QRegularExpression re("(authenticated successfully as ([^\\s]+@[^\\s]+)|Logging out current user)");
    QString result;
    const int limit = qMin(5, files.size());
    for (int i = limit - 1; i >= 0; --i) {
        QFile f(files[i].absoluteFilePath());
        if (!f.open(QIODevice::ReadOnly)) continue;
        const QString txt = QString::fromUtf8(f.readAll().right(512 * 1024));
        for (const auto &line : txt.split('\n')) {
            const auto m = re.match(line);
            if (m.hasMatch()) {
                if (!m.captured(2).isEmpty()) result = m.captured(2);
                else result.clear();
            }
        }
    }
    return result;
}

bool CodeForgeBackend::hasToken(const QString &accountId) const {
    const QString home = homeFor(accountId);
    const QString agyDir = home + "/.gemini/antigravity-cli";
    for (const QString &p : {
             agyDir + "/antigravity-oauth-token",
             agyDir + "/oauth_creds.json",
             agyDir + "/credentials.json",
             agyDir + "/auth.json",
             home + "/.config/antigravity/auth.json",
         }) {
        QFileInfo fi(p);
        if (fi.exists() && fi.size() > 2) return true;
    }
    return !accountEmail(accountId).isEmpty();
}

QVector<AccountInfo> CodeForgeBackend::listAccounts() const {
    QVector<AccountInfo> out;
    QStringList ids = {"-"};
    QDir root(m_accountsRoot);
    if (root.exists()) {
        for (const auto &d : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
            if (!d.startsWith('.')) ids.append(d);
        }
    }
    for (const auto &id : ids) {
        AccountInfo a;
        a.id = id;
        a.name = accountName(id);
        a.email = accountEmail(id);
        a.isMain = (id == "-");
        a.loggedIn = hasToken(id);
        a.plan = a.loggedIn ? "Google AI Pro" : "Free";
        a.homePath = homeFor(id);
        a.weekly = loadWeeklyStatus(id);
        out.append(a);
    }
    return out;
}

AccountInfo CodeForgeBackend::createAccount(const QString &name) const {
    const QString clean = name.trimmed();
    QString slug = clean.toLower();
    slug.replace(QRegularExpression("[^a-z0-9_-]+"), "-");
    slug = slug.remove(QRegularExpression("^-+|-+$"));
    if (slug.isEmpty()) slug = "acc-" + QString::number(QDateTime::currentSecsSinceEpoch());
    QString home = homeFor(slug);
    if (QFileInfo::exists(home)) {
        slug += "-" + QUuid::createUuid().toString(QUuid::WithoutBraces).left(4);
        home = homeFor(slug);
    }
    QDir().mkpath(home);
    if (!clean.isEmpty()) {
        QFile nf(home + "/.codeforge-name");
        if (nf.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            nf.write(clean.toUtf8());
        }
    }
    AccountInfo a;
    a.id = slug;
    a.name = clean.isEmpty() ? ("Pending Login (" + slug.left(8) + ")") : clean;
    a.homePath = home;
    a.weekly = loadWeeklyStatus(slug);
    return a;
}

void CodeForgeBackend::renameAccount(const QString &accountId, const QString &newName) const {
    if (accountId == "-") return;
    QFile nf(homeFor(accountId) + "/.codeforge-name");
    if (nf.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        nf.write(newName.trimmed().toUtf8());
    }
}

void CodeForgeBackend::logoutAccount(const QString &accountId) const {
    if (accountId == "-") return;
    const QString agyDir = homeFor(accountId) + "/.gemini/antigravity-cli";
    for (const QString &n : {"antigravity-oauth-token", "oauth_creds.json", "credentials.json", "auth.json"}) {
        QFile::remove(agyDir + "/" + n);
    }
}

void CodeForgeBackend::deleteAccount(const QString &accountId) const {
    if (accountId == "-") return;
    QDir(homeFor(accountId)).removeRecursively();
    QFile::remove(m_weeklyCacheDir + "/" + accountId);
}

WeeklyLimitStatus CodeForgeBackend::loadWeeklyStatus(const QString &accountId) const {
    WeeklyLimitStatus st;
    const QString fname = (accountId == "-") ? "_main" : accountId;
    QFile f(m_weeklyCacheDir + "/" + fname);
    if (!f.open(QIODevice::ReadOnly)) return st;
    const auto doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return st;
    const auto o = doc.object();
    for (const auto &v : o.value("items").toArray()) {
        const auto io = v.toObject();
        WeeklyLimitItem item;
        item.group = io.value("group").toString();
        item.remaining = io.value("remaining").toString("0%");
        item.percent = io.value("percent").toInt(0);
        item.resetsAt = io.value("resetsAt").toString();
        st.items.append(item);
    }
    st.resetLabel = o.value("resetLabel").toString();
    st.fiveHourPercent = o.value("fiveHourPercent").toInt(-1);
    st.fiveHourReset = o.value("fiveHourReset").toString();
    const qint64 fetched = o.value("fetchedAt").toInteger(0);
    st.needsRefresh = (fetched == 0) || ((QDateTime::currentSecsSinceEpoch() - fetched) > 3600);
    return st;
}

QVector<WeeklyLimitItem> CodeForgeBackend::parseWeeklyLines(const QString &raw) const {
    QVector<WeeklyLimitItem> out;
    static const QRegularExpression ansiRe("\\x1b\\[[0-9;?]*[ -/]*[@-~]");
    static const QRegularExpression pctRe("[0-9]+([.,][0-9]+)?%");
    for (const auto &rawLine : raw.split('\n')) {
        QString line = rawLine;
        line.remove(ansiRe);
        const int idx = line.toLower().indexOf("weekly limit");
        if (idx <= 0) continue;
        QString grp = line.left(idx).trimmed();
        const auto m = pctRe.match(line.mid(idx));
        if (!m.hasMatch()) continue;
        QString rem = m.captured(0);
        QString num = rem;
        num.remove('%').replace(',', '.');
        const int pct = qBound(0, qRound(num.toDouble()), 100);
        const QString tail = line.mid(idx + m.capturedEnd()).trimmed();
        if (grp.toLower().startsWith("gemini")) grp = "Gemini";
        else if (grp.toLower().contains("claude") && grp.toLower().contains("gpt")) grp = "Claude/GPT";
        out.append({grp, rem, pct, tail});
    }
    return out;
}

WeeklyLimitStatus CodeForgeBackend::refreshWeeklyFor(const QString &accountId, const AppSettings &s) const {
    const auto disc = discoverAgy(s.agyPath);
    if (!disc.found) return loadWeeklyStatus(accountId);
    QProcess proc;
    proc.setProcessEnvironment(isolatedEnv(accountId));
    proc.start(disc.path, {"usage", "--json"});
    if (!proc.waitForFinished(10000)) {
        proc.kill();
        return loadWeeklyStatus(accountId);
    }
    const QString out = QString::fromUtf8(proc.readAllStandardOutput() + proc.readAllStandardError());

    QVector<WeeklyLimitItem> items;
    int fiveHourPct = -1;
    QString fiveHourReset;

    auto fmtIsoReset = [](const QString &iso) -> QString {
        const QDateTime dt = QDateTime::fromString(iso, Qt::ISODate);
        if (dt.isValid()) return dt.toLocalTime().toString("dd.MM. HH:mm");
        return iso;
    };

    const auto doc = QJsonDocument::fromJson(out.toUtf8());
    if (doc.isObject()) {
        const auto groups = doc.object().value("command").toObject().value("data").toObject().value("groups").toArray();
        for (const auto &gv : groups) {
            const auto go = gv.toObject();
            QString gName = go.value("name").toString();
            if (gName.toLower().startsWith("gemini")) gName = "Gemini";
            else if (gName.toLower().contains("claude") && gName.toLower().contains("gpt")) gName = "Claude/GPT";
            for (const auto &bv : go.value("buckets").toArray()) {
                const auto bo = bv.toObject();
                const QString win = bo.value("window").toString();
                const double frac = bo.value("remaining_fraction").toDouble(-1.0);
                const int pct = frac >= 0.0 ? qBound(0, qRound(frac * 100.0), 100) : 0;
                const QString rStr = fmtIsoReset(bo.value("reset_time").toString());
                if (win == "5h") {
                    if (fiveHourPct < 0 || pct < fiveHourPct) {
                        fiveHourPct = pct;
                        fiveHourReset = rStr;
                    }
                } else {
                    items.append({gName, QString::number(pct) + "%", pct, rStr});
                }
            }
        }
    }
    if (items.isEmpty()) {
        items = parseWeeklyLines(out);
    }

    if (!items.isEmpty() || fiveHourPct >= 0) {
        WeeklyLimitStatus st;
        st.items = items;
        st.fiveHourPercent = fiveHourPct;
        st.fiveHourReset = fiveHourReset;
        QString firstReset;
        for (const auto &i : items) {
            if (!i.resetsAt.isEmpty()) { firstReset = i.resetsAt; break; }
        }
        st.resetLabel = firstReset.isEmpty()
            ? ("Updated " + QDateTime::currentDateTime().toString("HH:mm"))
            : ("Reset: " + firstReset);
        st.needsRefresh = false;

        QJsonArray arr;
        for (const auto &i : items) {
            QJsonObject io;
            io["group"] = i.group;
            io["remaining"] = i.remaining;
            io["percent"] = i.percent;
            io["resetsAt"] = i.resetsAt;
            arr.append(io);
        }
        QJsonObject root;
        root["items"] = arr;
        root["fetchedAt"] = QDateTime::currentSecsSinceEpoch();
        root["resetLabel"] = st.resetLabel;
        root["fiveHourPercent"] = st.fiveHourPercent;
        root["fiveHourReset"] = st.fiveHourReset;
        const QString fname = (accountId == "-") ? "_main" : accountId;
        QFile f(m_weeklyCacheDir + "/" + fname);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
        }
        return st;
    }
    return loadWeeklyStatus(accountId);
}

QVector<ConversationSummary> CodeForgeBackend::listConversations() const {
    QVector<ConversationSummary> out;
    const auto accounts = listAccounts();
    for (const auto &acc : accounts) {
        QDir dir(chatHistoryDir(acc.id));
        if (!dir.exists()) continue;
        for (const auto &fi : dir.entryInfoList({"*.json"}, QDir::Files)) {
            QFile f(fi.absoluteFilePath());
            if (!f.open(QIODevice::ReadOnly)) continue;
            const auto doc = QJsonDocument::fromJson(f.readAll());
            if (!doc.isObject()) continue;
            const auto o = doc.object();
            const auto turns = o.value("turns").toArray();
            const QString firstPrompt = turns.isEmpty() ? "" : turns[0].toObject().value("prompt").toString();
            ConversationSummary cs;
            cs.conversationId = o.value("conversationId").toString(fi.baseName());
            cs.accountId = acc.id;
            cs.accountName = acc.name;
            cs.title = o.value("title").toString(firstPrompt.left(48));
            if (cs.title.isEmpty()) cs.title = "Conversation";
            cs.preview = firstPrompt.left(100);
            cs.cwd = o.value("cwd").toString();
            cs.stepCount = turns.size();
            cs.updatedAt = o.value("updatedAt").toInteger(fi.lastModified().toMSecsSinceEpoch());
            cs.model = o.value("model").toString();
            out.append(cs);
        }
    }
    std::sort(out.begin(), out.end(), [](const auto &a, const auto &b) { return a.updatedAt > b.updatedAt; });
    return out;
}

ConversationDetail CodeForgeBackend::loadConversation(const QString &accountId, const QString &convId) const {
    ConversationDetail d;
    d.conversationId = convId;
    d.accountId = accountId;
    d.accountName = accountName(accountId);
    QFile f(chatHistoryDir(accountId) + "/" + convId + ".json");
    if (!f.open(QIODevice::ReadOnly)) return d;
    const auto doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return d;
    const auto o = doc.object();
    d.title = o.value("title").toString("Conversation");
    d.cwd = o.value("cwd").toString();
    d.model = o.value("model").toString();
    d.effort = o.value("effort").toString("medium");
    d.mode = o.value("mode").toString("accept-edits");
    d.updatedAt = o.value("updatedAt").toInteger();
    for (const auto &tv : o.value("turns").toArray()) {
        const auto to = tv.toObject();
        ChatTurn t;
        t.id = to.value("id").toString();
        t.prompt = to.value("prompt").toString();
        t.reasoning = to.value("reasoning").toString();
        t.response = to.value("response").toString();
        t.status = to.value("status").toString("done");
        t.error = to.value("error").toString();
        t.model = to.value("model").toString();
        t.effort = to.value("effort").toString("medium");
        t.mode = to.value("mode").toString("accept-edits");
        t.durationSecs = to.value("durationSecs").toDouble();
        t.inputTokens = to.value("inputTokens").toInt();
        t.outputTokens = to.value("outputTokens").toInt();
        t.thinkingTokens = to.value("thinkingTokens").toInt();
        t.cacheTokens = to.value("cacheTokens").toInt();
        t.costUsd = to.value("costUsd").toDouble();
        t.createdAt = to.value("createdAt").toInteger();
        for (const auto &tsv : to.value("tools").toArray()) {
            const auto tso = tsv.toObject();
            ChatToolStep ts;
            ts.id = tso.value("id").toString();
            ts.name = tso.value("name").toString();
            ts.title = tso.value("title").toString();
            ts.summary = tso.value("summary").toString();
            ts.status = tso.value("status").toString("done");
            ts.output = tso.value("output").toString();
            t.tools.append(ts);
        }
        d.turns.append(t);
    }
    return d;
}

void CodeForgeBackend::saveConversation(const ConversationDetail &detail) const {
    const QString dir = chatHistoryDir(detail.accountId);
    QDir().mkpath(dir);
    QJsonArray turnsArr;
    for (const auto &t : detail.turns) {
        QJsonArray toolsArr;
        for (const auto &ts : t.tools) {
            QJsonObject tso;
            tso["id"] = ts.id;
            tso["name"] = ts.name;
            tso["title"] = ts.title;
            tso["summary"] = ts.summary;
            tso["status"] = ts.status;
            tso["output"] = ts.output;
            toolsArr.append(tso);
        }
        QJsonObject to;
        to["id"] = t.id;
        to["prompt"] = t.prompt;
        to["reasoning"] = t.reasoning;
        to["response"] = t.response;
        to["tools"] = toolsArr;
        to["status"] = t.status;
        to["error"] = t.error;
        to["model"] = t.model;
        to["effort"] = t.effort;
        to["mode"] = t.mode;
        to["durationSecs"] = t.durationSecs;
        to["inputTokens"] = t.inputTokens;
        to["outputTokens"] = t.outputTokens;
        to["thinkingTokens"] = t.thinkingTokens;
        to["cacheTokens"] = t.cacheTokens;
        to["costUsd"] = t.costUsd;
        to["createdAt"] = t.createdAt;
        turnsArr.append(to);
    }
    QJsonObject root;
    root["conversationId"] = detail.conversationId;
    root["accountId"] = detail.accountId;
    root["accountName"] = detail.accountName;
    root["title"] = detail.title;
    root["cwd"] = detail.cwd;
    root["model"] = detail.model;
    root["effort"] = detail.effort;
    root["mode"] = detail.mode;
    root["updatedAt"] = detail.updatedAt ? detail.updatedAt : QDateTime::currentMSecsSinceEpoch();
    root["turns"] = turnsArr;

    QFile f(dir + "/" + detail.conversationId + ".json");
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    }
}

void CodeForgeBackend::deleteConversation(const QString &accountId, const QString &convId) const {
    QFile::remove(chatHistoryDir(accountId) + "/" + convId + ".json");
}
